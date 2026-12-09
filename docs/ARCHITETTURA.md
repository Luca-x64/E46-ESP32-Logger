# Architettura e manutenzione

## Flusso dei dati

```text
DME MS42 → FT232R/USB Host → DS2 → AnalogSnapshot e frame
                                   ├── console USB-UART → dashboard e log PC
                                   ├── DisplayUi::Model → OLED e digit
                                   └── target Wi-Fi → storico e archivio → API HTTP → Web e Android
```

La lettura MS42 produce lo snapshot decodificato per il pannello e la console. Il target Wi-Fi conserva i frame e la marcia stimata per lo storico live e i viaggi in flash. Le pagine controllano soltanto i valori mostrati. [Formato, tempi e decoder](MS42.md)

## Mappa del codice

| Area | Punto d’ingresso e responsabilità |
|---|---|
| Firmware | [main.cpp](../src/main.cpp) coordina USB, console e pannello MS42. [gpio_monitor.cpp](../src/gpio_monitor.cpp) gestisce i bus diretti. [esp32_board.h](../src/esp32_board.h) raccoglie la validazione dei pin, il pulsante e l’avvio della console |
| USB FTDI | [usb_host_runtime.h](../include/usb_host_runtime.h) coordina daemon USB ed eventi client. [ftdi_host.h](../include/ftdi_host.h) possiede le risorse asincrone e [ftdi_protocol.h](../include/ftdi_protocol.h) interpreta descrittori e pacchetti |
| MS42 | [ms42_ds2.h](../include/ms42_ds2.h) valida framing, eco e checksum. [ms42_analog.h](../include/ms42_analog.h) converte i dati. [ms42_monitor.h](../include/ms42_monitor.h) gestisce ciclo, budget, STOP e freschezza |
| Pannello | [display_ui.h](../include/display_ui.h) produce `PageView` e stima la marcia. [display_gpio.h](../include/display_gpio.h) pilota il digit. [oled_layout.h](../include/oled_layout.h) e [ssd1309.h](../include/ssd1309.h) compongono e trasmettono il framebuffer |
| Wi-Fi e flash | [ms42_wifi.cpp](../src/ms42_wifi.cpp) serve API e asset [web](../web/). [ms42_wifi_recovery.h](../include/ms42_wifi_recovery.h) gestisce i tentativi di recupero. [ms42_wifi_recorder.cpp](../src/ms42_wifi_recorder.cpp) salva i viaggi tramite [TripArchive](../include/ms42_trip_archive.h) |
| PC | La dashboard e la cattura temporizzata condividono apertura seriale, parsing di stato e conferma di STOP. Il registratore valida e salva i frame. [Dashboard](../scripts/ms42_dashboard.py) · [Cattura temporizzata](../scripts/ms42_live_capture.py) · [Registrazione](../scripts/ms42_recording.py) · [Report HTML](../scripts/ms42_plot.py) |
| Android | [Sorgenti Kotlin](../android/app/src/main/java/it/e46/monitor/). `MainActivity` coordina UI e polling, `MonitorNetwork` lega le richieste alla rete dell’ESP32, `TripStore` sincronizza ed esporta, `DiagnosticLog` conserva la diagnostica locale |

Il daemon USB gestisce gli eventi della libreria. Il loop Arduino possiede stato client, snapshot e comandi di acquisizione. Il task HTTP usa snapshot e una casella comandi per chiedere operazioni al loop. Le scritture flash passano per una coda verso un task dedicato. Mantieni queste responsabilità quando aggiungi comandi o uscite.

## Configurazione e contratto dei campioni

- PlatformIO verifica i GPIO e genera il profilo C++ con i parametri della marcia nella directory di build di ciascun target. La dashboard PC legge il JSON e confronta l’identità delle pagine con `UI_STATE`. [Profilo del pannello](../config/display.json) · [Parametri della marcia](../scripts/ms42_gear.py)
- Dopo circa 3 s lo snapshot scade. Un errore o un cambio di connessione lo invalida subito. `MS42_MONITOR` comunica stato, età, contatori e `gear=0..5`. `MS42_DATA` mostra le misure e `MS42_FRAME` riporta l’esito e i byte della risposta.
- `gear=0` indica una stima indisponibile. OLED, digit e Web usano la stima del firmware. La dashboard PC la usa quando pubblicata e i CSV PC la ricalcolano dai frame grezzi.
- Il loop elabora STOP prima di programmare nuovi invii. Una transazione già partita può completarsi o terminare con errore. La navigazione lascia invariata la cadenza di acquisizione.

## API e registrazione Wi-Fi

| Richiesta | Contratto |
|---|---|
| `GET /api/config` | Catalogo e ordine dei campi, pagine, soglie, token del boot e capienza OTA |
| `GET /api/live?boot=…&after=…` | Stato, ultimo campione fresco e fino a 32 campioni dello storico di 10 min per risposta. `more` indica dati da scaricare. `after` vale per lo stesso `boot` |
| `GET /api/trips?before=…` | Elenco paginato dei viaggi archiviati, con ID in stringa decimale |
| `GET /api/trip?id=…&offset=…` | Fino a 32 campioni paginati, con frame grezzo e valori nell’ordine dichiarato da `/api/config` |
| `POST /api/start`, `/api/stop`, `/api/retry`, `/api/restart` | Operazioni via `X-E46-Token`. Il token cambia al riavvio. I client aggiornano il proprio cursore/configurazione al cambio boot |
| `POST /api/firmware` | Corpo binario con `X-E46-Token` e `X-E46-OTA-Key`. `otaMaxBytes` in `/api/config` indica la capienza disponibile e vale zero se l’OTA è disabilitato. |

Il modulo OTA gestisce la chiave, la scrittura dell’immagine e la conferma o il rollback al riavvio. Il task del monitor autorizza l’aggiornamento a letture ferme e archivio inattivo. Durante la scrittura sospende l’avvio delle letture e i riavvii automatici. Il modulo valida l’immagine di `esp32s3-ms42-wifi` prima di selezionare la partizione per il prossimo avvio. Chiave OTA e password Wi-Fi sono salvate in NVS. [Modulo OTA](../src/ms42_ota.cpp) · [Procedura OTA](GUIDA_UTENTE.md#aggiornare-il-firmware-via-wi-fi-ota)

L’archivio usa LittleFS in `/e46flash/trips`, con budget di 2,75 MiB. Una parte contiene un header `E46T` v1 da 24 byte e record da 52 byte con CRC, tempo relativo, marcia e frame. La rotazione apre una nuova parte ogni 4 ore. Le scritture vengono sincronizzate ogni 5 secondi e a chiusura. Al riavvio si recupera il prefisso integro. A spazio esaurito si liberano prima i viaggi conclusi più vecchi, poi gli interrotti, preservando il viaggio attivo. Un errore di scrittura viene esposto all’API mentre la vista Live può continuare.

Android scarica e verifica le pagine, mantiene i parziali e completa i file JSONL locali in modo atomico. Il debug APK segue la [procedura Android](INSTALLAZIONE_APK.md). I log diagnostici ruotano a 128 KiB con un massimo di 10 file. I viaggi e i preset restano negli archivi dell’app.

## Percorso GPIO per CAN, K-Line e I-bus

Il target `esp32s3` usa il firmware GPIO per K-Line ISO 9141-2 con transceiver, CAN in ascolto e I-bus in ricezione. I bus sono disabilitati nel profilo standard. Per assegnare i GPIO e abilitare i bus usa `include/local_config.h`. [Parametri GPIO](../src/gpio_config.h) · [Modello di configurazione locale](../include/local_config.example.h)

- [KLine.h](../lib/CarCore/KLine.h) gestisce slow init, header, checksum, discovery PID e polling Mode 01. [CarCore.h](../lib/CarCore/CarCore.h) contiene le conversioni OBD, Store e parser I-bus. I PID OBD di questo percorso appartengono a un protocollo diverso dal blocco DS2 MS42.
- [vehicle_profile.h](../include/vehicle_profile.h) contiene le tabelle CAN e le regole volante/cruise ancora vuote. Per assegnare i segnali servono catture della vettura e un’interfaccia elettrica dedicata.

## Strumenti PC

La dashboard seriale e la cattura temporizzata registrano le sessioni in `logs/realtime/` per impostazione predefinita. Il generatore salva i report HTML in `logs/charts/`. CMake compila il decoder a riga di comando per analizzare i frame salvati. [Uso degli strumenti PC](GUIDA_UTENTE.md#monitor-e-registrazione-pc) · [Decodifica](GUIDA_UTENTE.md#decodificare-un-frame-sul-pc)
