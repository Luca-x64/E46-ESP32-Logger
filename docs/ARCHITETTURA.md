# Architettura e manutenzione

## Flusso dei dati

```text
DME MS42 → FT232R/USB Host → DS2 → AnalogSnapshot
                                   ├── Store, console USB-UART → dashboard e log PC
                                   ├── DisplayUi::Model → OLED e digit
                                   └── History + coda viaggi → API HTTP → browser e Android
```

Il monitor accetta un solo tipo di lettura MS42. La pagina corrente seleziona quali valori mostrare. Il firmware registra e pubblica i campioni indipendentemente dalla pagina. [Formato, tempi e decoder](MS42.md)

## Mappa del codice

| Area | Punto d’ingresso e responsabilità |
|---|---|
| Firmware | [main.cpp](../src/main.cpp) valida pin e avvia i driver. [ms42_monitor_app.h](../include/ms42_monitor_app.h) collega USB, controller, comandi, display e pubblicazione |
| USB FTDI | [usb_host_runtime.h](../include/usb_host_runtime.h) coordina daemon USB ed eventi client. [ftdi_host.h](../include/ftdi_host.h) possiede le risorse asincrone e [ftdi_protocol.h](../include/ftdi_protocol.h) interpreta descrittori e pacchetti |
| MS42 | [ms42_ds2.h](../include/ms42_ds2.h) valida framing, eco e checksum. [ms42_analog.h](../include/ms42_analog.h) converte i dati. [ms42_monitor.h](../include/ms42_monitor.h) gestisce ciclo, budget, STOP e freschezza |
| Pannello | [display_ui.h](../include/display_ui.h) produce `PageView` e stima la marcia. [display_gpio.h](../include/display_gpio.h) gestisce ingresso e digit. [oled_layout.h](../include/oled_layout.h) e [ssd1309.h](../include/ssd1309.h) compongono e trasmettono il framebuffer |
| Wi-Fi e flash | [ms42_wifi.cpp](../src/ms42_wifi.cpp) serve API e asset [web](../web/). [ms42_wifi_recovery.h](../include/ms42_wifi_recovery.h) gestisce i tentativi di recupero. [ms42_wifi_recorder.cpp](../src/ms42_wifi_recorder.cpp) salva i viaggi tramite [TripArchive](../include/ms42_trip_archive.h) |
| PC | [ms42_dashboard.py](../scripts/ms42_dashboard.py) legge la seriale e invia i comandi. [ms42_recording.py](../scripts/ms42_recording.py) valida e salva i frame. [ms42_plot.py](../scripts/ms42_plot.py) genera il report HTML |
| Android | [Sorgenti Kotlin](../android/app/src/main/java/it/e46/monitor/). `MainActivity` coordina UI e polling, `MonitorNetwork` lega le richieste alla rete dell’ESP32, `TripStore` sincronizza ed esporta, `DiagnosticLog` conserva la diagnostica locale |

Il daemon USB gestisce gli eventi della libreria. Il loop Arduino possiede stato client, snapshot e comandi di acquisizione. Il task HTTP usa snapshot e una casella comandi per chiedere operazioni al loop. Le scritture flash passano per una coda verso un task dedicato. Mantieni queste responsabilità quando aggiungi comandi o uscite.

## Configurazione e contratto dei campioni

- **Pannello e pagine:** modifica [config/display.json](../config/display.json). Il [generatore](../scripts/display_config.py) verifica i GPIO, crea il profilo C++ e include i parametri della marcia da [ms42_gear.py](../scripts/ms42_gear.py). PlatformIO e CMake rigenerano l’header. La dashboard PC legge il JSON e usa l’identità delle pagine esposta da `UI_STATE`.
- **Freschezza:** uno snapshot MS42 diventa scaduto dopo 3 s. Un errore o cambio di connessione lo invalida. Conserva la distinzione tra dato assente e zero effettivo. `MS42_MONITOR` comunica stato, età, contatore e `gear=0..5`. Le righe `MS42_DATA` mostrano le misure e `MS42_FRAME` conserva il frame grezzo.
- **Marcia:** `0` indica stima indisponibile. Il firmware alimenta OLED, digit e web con la stessa stima. Il PC usa la stima del firmware quando pubblicata. Nei CSV PC è calcolata dai frame grezzi. Cambi al calcolo vanno mantenuti coerenti fra Python e C++, con replay di regressione.
- **Terminazione:** elabora STOP prima di programmare nuovi invii. La transazione pendente deve concludersi o terminare con errore. Mantieni la stessa cadenza al cambio pagina.

## API e registrazione Wi-Fi

| Richiesta | Contratto |
|---|---|
| `GET /api/config` | Catalogo e ordine dei campi, pagine, soglie, token del boot e capienza OTA |
| `GET /api/live?boot=…&after=…` | Stato, ultimo campione fresco e storico di 10 min. Il cursore segue la sequenza del boot |
| `GET /api/trips?before=…` | Elenco paginato dei viaggi archiviati, con ID in stringa decimale |
| `GET /api/trip?id=…&offset=…` | Fino a 32 campioni paginati, con frame grezzo e valori nell’ordine dichiarato da `/api/config` |
| `POST /api/start`, `/api/stop`, `/api/retry`, `/api/restart` | Operazioni via `X-E46-Token`. Il token cambia al riavvio. I client aggiornano il proprio cursore/configurazione al cambio boot |
| `POST /api/firmware` | Corpo binario con `X-E46-Token` e `X-E46-OTA-Key`. `otaMaxBytes` in `/api/config` indica la capienza disponibile e vale zero se l’OTA è disabilitato. |

Il task del monitor riserva l’OTA a letture ferme e archivio inattivo. Durante la scrittura sospende l’avvio di letture e i riavvii automatici. Il server valida l’immagine di `esp32s3-ms42-wifi` prima di selezionare la partizione per il prossimo avvio. Chiave OTA e password Wi-Fi sono salvate in NVS. [Procedura OTA](GUIDA_UTENTE.md#aggiornare-il-firmware-via-wi-fi-ota)

L’archivio usa LittleFS in `/e46flash/trips`, con budget di 2,75 MiB. Una parte contiene un header `E46T` v1 da 24 byte e record da 52 byte con CRC, tempo relativo, marcia e frame. La rotazione apre una nuova parte ogni 4 ore. Le scritture vengono sincronizzate ogni 5 secondi e a chiusura. Al riavvio si recupera il prefisso integro. A spazio esaurito si liberano prima i viaggi conclusi più vecchi, poi gli interrotti, preservando il viaggio attivo. Un errore di scrittura viene esposto all’API mentre la vista Live può continuare.

Android scarica e verifica le pagine, mantiene i parziali e completa i file JSONL locali in modo atomico. Il debug APK segue la [procedura Android](INSTALLAZIONE_APK.md). I log diagnostici ruotano a 128 KiB con un massimo di 10 file. I viaggi e i preset restano negli archivi dell’app.

## Percorso GPIO legacy

Il target `esp32s3` contiene codice separato per ISO 9141-2 su UART con transceiver, CAN in ascolto e I-bus in ricezione. Il profilo standard tiene questi bus disabilitati. [config.h](../include/config.h) raccoglie i parametri di runtime e [local_config.example.h](../include/local_config.example.h) è la base per eventuali override locali. Il monitor USB impone i bus GPIO disabilitati.

- [KLine.h](../lib/CarCore/KLine.h) gestisce slow init, header, checksum, discovery PID e polling Mode 01. [CarCore.h](../lib/CarCore/CarCore.h) contiene le conversioni OBD, Store e parser I-bus. I PID OBD di questo percorso appartengono a un protocollo diverso dal blocco DS2 MS42.
- [vehicle_profile.h](../include/vehicle_profile.h) contiene le tabelle CAN e regole volante/cruise ancora vuote. Per attivarle servono un’interfaccia elettrica, catture della vettura e test dedicati.

## Come modificare e verificare

| Modifica | Prima verifica |
|---|---|
| Pin, layout o antirimbalzo | Valida il JSON, esegui `display_ui_tests` e `ssd1309_tests`, poi prova con `esp32s3-oled-demo` |
| FTDI, DS2 o decoder | Usa i test collegati nel [riferimento MS42](MS42.md#test-e-riferimenti). Confronta la CLI su un frame conservato |
| Stima marcia | Esegui i test display e il [replay v3/v4](STATO_E_VERIFICHE.md#stima-marcia) |
| API, archivio o strumenti PC | Esegui `ms42_wifi_tests` e `dashboard_tests`. Prova il Web in locale tramite [anteprima](GUIDA_UTENTE.md#dashboard-wi-fi-e-viaggi-sulla-scheda) |
| Android | Esegui `:app:assembleDebug :app:testDebugUnitTest`, poi collauda sul telefono con la [procedura APK](INSTALLAZIONE_APK.md) |

Prima di consegnare una modifica, esegui CTest, compila il target firmware interessato e registra nello [stato](STATO_E_VERIFICHE.md) se hai verificato simulazione, build, upload o prova con la vettura. Conserva le catture originali in `logs/reference/` e i relativi esiti in `docs/evidenze/`. Le nuove sessioni PC finiscono in `logs/realtime/`, esclusa da Git. [Comandi di verifica](GUIDA_UTENTE.md#test-e-decodifica-senza-auto)
