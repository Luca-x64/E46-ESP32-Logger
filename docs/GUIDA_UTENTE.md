# Guida operativa

Esegui i comandi dalla radice di `E46-ESP32`. [Hardware](APPUNTI_HARDWARE.md) · [Stato del progetto](STATO_E_VERIFICHE.md)

## Scegliere il firmware

| Ambiente PlatformIO | Uso | Acquisizione MS42 |
|---|---|---|
| `esp32s3-ms42-monitor` (predefinito) | Vettura via FTDI, pannello e console USB-UART | READ, START o LIVE espliciti |
| `esp32s3-ms42-wifi` | Monitor, dashboard web e viaggi in flash | Avvio automatico quando il FTDI è pronto |
| `esp32s3` | Predisposizione CAN, K-Line diretta e I-bus via transceiver | Bus GPIO disabilitati nel profilo standard |

Usa `-e` per scegliere il firmware da caricare. Per configurare i bus diretti del target `esp32s3`, copia `include/local_config.example.h` in `include/local_config.h`, imposta i GPIO e abilita soltanto il bus cablato tramite transceiver. [Configurazione GPIO](ARCHITETTURA.md#percorso-gpio-per-can-k-line-e-i-bus) · [Comandi e vincoli MS42](MS42.md)

## Compilazione e upload Windows

Con Python 3 e il launcher `py` disponibili, prepara l’ambiente una sola volta.

```powershell
py -3 -m venv .tools\venv
& .\.tools\venv\Scripts\python.exe -m pip install 'platformio>=6,<7' pyserial
```

Compila il monitor Wi-Fi e individua la porta del bridge USB-UART.

```powershell
$py = '.\.tools\venv\Scripts\python.exe'
$env:PLATFORMIO_CORE_DIR = Join-Path $PWD '.platformio-windows'
$env:PLATFORMIO_BUILD_DIR = Join-Path $PWD '.pio-windows\build'
& $py -m platformio run -e esp32s3-ms42-wifi
& $py -m serial.tools.list_ports -v
```

Per caricare, chiudi le applicazioni che occupano la porta. Sostituisci `COM5` con la porta rilevata. Il comando usa il profilo attuale e sostituisce il firmware applicativo sulla scheda.

```powershell
& $py -m platformio run -e esp32s3-ms42-wifi -t upload --upload-port COM5
& $py -m platformio device monitor --port COM5 --baud 115200
```

Per usare il monitor con avvio manuale, sostituisci il target con `esp32s3-ms42-monitor`.

## Avvio su Linux / EndeavourOS

Crea una venv Linux separata da quella Windows. Per scegliere la porta, cerca il bridge USB-UART con `serial.tools.list_ports`. Se mancano i permessi, controlla il gruppo del dispositivo o le regole udev. [Regole udev PlatformIO](https://docs.platformio.org/en/stable/core/installation/udev-rules.html)

```bash
python3 -m venv .venv
. .venv/bin/activate
python -m pip install 'platformio>=6,<7' pyserial
python -m serial.tools.list_ports -v
python -m platformio run -e esp32s3-ms42-wifi
python -m platformio run -e esp32s3-ms42-wifi -t upload --upload-port /dev/ttyACM0
```

Sostituisci `/dev/ttyACM0` con la porta effettiva. Per il monitor PC usa `bash Apri-monitor-MS42.sh --port /dev/ttyACM0`, con la venv attiva, oppure imposta `PYTHON` al suo interprete.

## Configurare pulsante, OLED e display a sette segmenti

Modifica [config/display.json](../config/display.json) seguendo la [tabella del cablaggio](APPUNTI_HARDWARE.md#configurazione-del-pannello). Il profilo include GPIO assegnati a pulsante, OLED e digit. Usa `-1` per un GPIO non assegnato e abilita soltanto le periferiche collegate. PlatformIO genera `display_config_generated.h` nella cartella di build del target.

```powershell
& $py scripts/display_config.py
```

L’elenco `pages` definisce ordine, titolo, layout `rows` o `grid` e campi. I nomi ammessi sono in `FIELDS`. Dopo una modifica, ricompila, carica il firmware e riavvia la dashboard PC. La sincronizzazione in console usa l’identità delle pagine. Una modifica ai soli GPIO lascia valida la corrispondenza delle pagine. [Validatore e generatore](../scripts/display_config.py)

## Display OLED SSD1309

Con il monitor, un OLED configurato mostra **Attesa dati ECU** all’avvio e **Dati scaduti** quando perde le letture. Il pulsante o `n` seguito da Invio avanzano di una pagina. Senza pulsante, il monitor può ruotare con dati freschi usando `oled.rotate_ms`. Il digit mostra la stima `1–5` o `-`.

Se l’OLED resta spento, cerca `OLED_READY` o `OLED_UNAVAILABLE` sulla console a 115200 baud. Nel firmware Wi-Fi, **Live → Diagnostica del collegamento → OLED SSD1309** indica i GPIO, l’indirizzo rilevato e gli errori I²C. **Comandi accettati** indica che il controller ha risposto ai comandi sul bus.

## Monitor e registrazione PC

Il launcher Windows usa COM5. Chiudi il monitor seriale di PlatformIO prima di aprire la dashboard. Per scegliere un’altra porta, avvia lo script Python con `--port`. [Launcher Windows](../Apri-monitor-MS42.cmd)

```powershell
& $py scripts/ms42_dashboard.py --port COM5
```

Con il firmware monitor, **L** avvia LIVE, **S** ferma nuovi invii e **Q** esce tentando STOP. **N** o **Spazio** avanzano di pagina. In un terminale seriale usa `READ_MS42`, `START_MS42`, `LIVE_MS42`, `STOP_MS42`, `STATUS_MS42` o `n`, ciascuno seguito da Invio.

La dashboard salva ogni sessione reale in `logs/realtime/`. `console.log` contiene i byte originali, `events.jsonl` gli eventi con timestamp, `samples.csv` i frame validi decodificati e `session.json` il riepilogo. Con campioni disponibili, l’uscita genera un HTML autonomo in `logs/charts/`. Con `--log-dir` personalizzato il report è `report.html` nella sessione. Una chiusura forzata può lasciare STOP senza conferma e il riepilogo aperto. Per rigenerare i report dopo una chiusura:

```powershell
& $py scripts/ms42_plot.py --all
```

Per una cattura temporizzata, usa il firmware `esp32s3-ms42-monitor` e lascia l’acquisizione ferma con FTDI collegato. Lo script controlla stato e contatori del trasporto, invia LIVE e attende la conferma di STOP al termine.

```powershell
& $py scripts/ms42_live_capture.py --port COM5 --seconds 60
```

## Dashboard Wi-Fi e viaggi sulla scheda

Con `esp32s3-ms42-wifi`, leggi la password di **E46-Monitor** dalla riga `MS42_WIFI ssid=… password=…` della console di avvio. Connetti il telefono a quella rete, anche se il sistema segnala assenza di Internet, e apri `http://192.168.4.1`. La vista Live mostra l’ultimo dato fresco e fino a dieci minuti di storico. In **Viaggi** puoi scaricare CSV o HTML autonomi.

**Stop** chiude il viaggio dopo l’eventuale transazione in corso, **Avvia** riprende la lettura. **Riprova collegamento** recupera il trasporto. **Riavvia monitor** riavvia la scheda. La registrazione sulla scheda prosegue quando il telefono si scollega. [Conservazione e recupero dei viaggi](ARCHITETTURA.md#api-e-registrazione-wi-fi)

### Aggiornare il firmware via Wi-Fi (OTA)

1. Carica via **USB** la prima build `esp32s3-ms42-wifi` che include l’OTA. Apri la console a **115200 baud** e conserva la chiave mostrata sulla riga `MS42_OTA key=…`. La chiave OTA è separata dalla password di **E46-Monitor** e resta salvata sulla scheda.
2. Compila `esp32s3-ms42-wifi` e usa il suo `firmware.bin`. Con l’ambiente Windows della guida si trova in `.pio-windows/build/esp32s3-ms42-wifi/`. Con la configurazione Linux della guida si trova in `.pio/build/esp32s3-ms42-wifi/`.
3. A vettura ferma, con alimentazione stabile, collegati a **E46-Monitor** e apri `http://192.168.4.1`. Premi **Stop** se l’acquisizione è in corso e attendi la fine del salvataggio.
4. In fondo a **Live**, apri **Aggiorna firmware**, scegli `firmware.bin`, inserisci la chiave OTA e premi **Carica e riavvia**. Dopo il riavvio, ricollegati a **E46-Monitor** e ricarica la pagina.

Il trasferimento scrive nella partizione inattiva e la seleziona per il riavvio dopo la verifica dell’immagine. Con rollback abilitato, l’applicazione in attesa di verifica si conferma dopo l’avvio della rete e del server, oppure chiede di tornare alla versione precedente. Se serve ripristinare il firmware via cavo, usa la porta **UART**. [OTA Espressif](https://docs.espressif.com/projects/esp-idf/en/v4.4.8/esp32s3/api-reference/system/ota.html)

## App Android E46 Monitor

La procedura per compilare e installare il debug APK è in [INSTALLAZIONE_APK.md](INSTALLAZIONE_APK.md).

## Decodificare un frame sul PC

Compila `ms42_decode` con CMake e un compilatore C++17. Su Windows puoi usare il prompt per sviluppatori di Visual Studio.

```bash
cmake -S . -B build/host
cmake --build build/host --config Release
```

La CLI restituisce JSON. Passa un frame esadecimale di 38 byte senza eco.

```powershell
.\build\host\Release\ms42_decode.exe 1226A0000000000000005B5C545BB0000015C48FEDA078718000800000000000000008080036
```

Con generatori a configurazione singola il binario si trova direttamente in `build/host`.
