# Guida operativa

Esegui i comandi dalla radice di `E46-ESP32`. Per lavorare senza vettura puoi usare la demo hardware, le anteprime sul PC o i test. [Hardware](APPUNTI_HARDWARE.md) · [Stato delle prove](STATO_E_VERIFICHE.md)

## Scegliere il firmware

| Ambiente PlatformIO | Uso | Acquisizione MS42 |
|---|---|---|
| `esp32s3-oled-demo` | Prova di pulsante, OLED e digit insieme | Dati simulati |
| `esp32s3-digit-demo` | Verifica del cablaggio mostrando 0–9 e `-` | Dati simulati |
| `esp32s3-ms42-monitor` | Vettura via FTDI, pannello e console USB-UART | READ, START o LIVE espliciti |
| `esp32s3-ms42-wifi` | Monitor, dashboard web e viaggi in flash | Avvio automatico quando il FTDI è pronto |
| `esp32s3-usb-enumeration`, `esp32s3-usb-probe` | Enumerazione o verifica FTDI 9600 8N1 | Solo operazioni USB/FTDI |
| `esp32s3-ms42-probe` | Prova di una richiesta DS2 alla volta | READ esplicito |
| `esp32s3` | Target predefinito legacy | Bus GPIO disabilitati nel profilo standard |

Imposta sempre il target con `-e` per scegliere il comportamento dopo l’avvio. Il target del monitor e quello Wi-Fi condividono il decoder e il pannello. [Comandi e vincoli MS42](MS42.md)

## Compilazione e upload Windows

Con Python 3 e il launcher `py` nel PATH, prepara l’ambiente una sola volta:

```powershell
py -3 -m venv .tools\venv
& .\.tools\venv\Scripts\python.exe -m pip install 'platformio>=6,<7' pyserial
```

Per compilare la demo del pannello e trovare la porta del bridge USB-UART:

```powershell
$py = '.\.tools\venv\Scripts\python.exe'
$env:PLATFORMIO_CORE_DIR = Join-Path $PWD '.platformio-windows'
$env:PLATFORMIO_BUILD_DIR = Join-Path $PWD '.pio-windows\build'
& $py -m platformio run -e esp32s3-oled-demo
& $py -m serial.tools.list_ports -v
```

Per caricare, chiudi le applicazioni che occupano la porta. Sostituisci `COM5` con la porta rilevata. Il comando usa il profilo attuale e sostituisce il firmware applicativo sulla scheda.

```powershell
& $py -m platformio run -e esp32s3-oled-demo -t upload --upload-port COM5
& $py -m platformio device monitor --port COM5 --baud 115200
```

Per tornare al monitor, rifai l’upload con `-e esp32s3-ms42-monitor` o `-e esp32s3-ms42-wifi`. Lo [script PowerShell del progetto](../scripts/usb-host-probe.ps1) offre anche `-OledDemo`, `-DigitDemo`, `-Ms42Monitor`, `-Ms42Wifi`, `-EnumerationOnly` e `-Ms42Read`. Aggiungi `-Upload -Port COM5` solo quando vuoi flashare.

## Avvio su Linux / EndeavourOS

Installa Python, PlatformIO e PySerial nella stessa venv. Usa una cartella diversa dall’ambiente Windows. Il bridge della scheda compare di solito come `/dev/ttyACM*`. Verifica nome e gruppo del dispositivo. Su Arch il gruppo è spesso `uucp`. [Regole udev PlatformIO](https://docs.platformio.org/en/stable/core/installation/udev-rules.html)

```bash
python3 -m venv .venv
. .venv/bin/activate
python -m pip install 'platformio>=6,<7' pyserial
python -m serial.tools.list_ports -v
python -m platformio run -e esp32s3-oled-demo
python -m platformio run -e esp32s3-oled-demo -t upload --upload-port /dev/ttyACM0
```

Sostituisci `/dev/ttyACM0` con la porta effettiva. Per il monitor PC usa `bash Apri-monitor-MS42.sh --port /dev/ttyACM0`, con la venv attiva, oppure imposta `PYTHON` al suo interprete.

## Configurare pulsante, OLED e display a sette segmenti

Modifica [config/display.json](../config/display.json) seguendo la [tabella del cablaggio](APPUNTI_HARDWARE.md#configurazione-del-pannello). Distingui GPIO della scheda e piedini del componente. Il profilo parte con `-1` per tutti i GPIO. Abilita soltanto le periferiche collegate. Il build genera [display_config_generated.h](../include/display_config_generated.h) dal JSON.

```powershell
& $py scripts/display_config.py
```

Le sezioni `pages` definiscono ordine, titolo, layout `rows` o `grid` e campi. I nomi ammessi sono in `FIELDS` nel [validatore](../scripts/display_config.py). Dopo una modifica, ricompila, carica la build e riavvia la dashboard PC. Il nuovo protocollo confronta i layout delle pagine anche quando cambiano i soli GPIO.

## Display OLED SSD1309

Con il monitor, un OLED configurato mostra **Attesa dati ECU** all’avvio e **Dati scaduti** quando perde le letture. Il pulsante o `n` seguito da Invio avanzano di una pagina. Senza pulsante, il monitor può ruotare con dati freschi usando `oled.rotate_ms`. Il digit mostra la stima `1–5` o `-`.

Se l’OLED resta spento, apri **Live → Diagnostica del collegamento** e leggi **OLED SSD1309**. La voce mostra i GPIO usati, l’eventuale indirizzo rilevato e distingue la mancata risposta I²C da un errore durante l’invio. **Comandi accettati** indica che il controller ha confermato i comandi sul bus. Premi **Accendi tutti i pixel** per provare il pannello per 1,5 secondi, indipendentemente dal contenuto della memoria video.

### Provare l’OLED con dati simulati

Alimenta l’ESP32 dal PC tramite il bridge USB-UART, con il pannello collegato. Carica `esp32s3-oled-demo`. Le pagine cambiano ogni 4 secondi, il pulsante anticipa il cambio e il digit segue la marcia simulata.

Alla console a 115200 baud, `OLED_READY` indica che il display risponde, `OLED_UNAVAILABLE` segnala un mancato riscontro e `DISPLAY_DEMO navigation=button` conferma la pressione. Per vedere tutte le cifre, abilita il digit nel JSON e carica `esp32s3-digit-demo`.

Per provare l’OLED via OTA, compila il target separato `esp32s3-ms42-wifi-oled-test`. Il suo `firmware.bin` è nella cartella di build di quel target. Il test mostra tutti i pixel, righe e scacchiera, alternandoli ogni 4 secondi. Il profilo di test mantiene la dashboard e l’OTA, così puoi ricaricare il `firmware.bin` del monitor dalla stessa GUI.

## Monitor e registrazione PC

Il launcher Windows [Apri-monitor-MS42.cmd](../Apri-monitor-MS42.cmd) usa COM5. Per un’altra porta, o per provare le pagine sul PC, esegui:

```powershell
& $py scripts/ms42_dashboard.py --port COM5
& $py scripts/ms42_dashboard.py --demo --once --page temperature
```

Con il firmware monitor, **L** avvia LIVE, **S** ferma nuovi invii e **Q** esce tentando STOP. **N** o **Spazio** avanzano di pagina. In un terminale seriale usa `READ_MS42`, `START_MS42`, `LIVE_MS42`, `STOP_MS42`, `STATUS_MS42` o `n`, ciascuno seguito da Invio. `READ_MS42` è il solo comando di lettura del probe DS2.

La dashboard salva ogni sessione reale in `logs/realtime/`. `console.log` contiene i byte originali, `events.jsonl` gli eventi con timestamp, `samples.csv` i frame validi decodificati e `session.json` il riepilogo. Con campioni disponibili, l’uscita genera un HTML autonomo in `logs/charts/`. Con `--log-dir` personalizzato il report è `report.html` nella sessione. Una chiusura forzata può lasciare STOP senza conferma e il riepilogo aperto. Per rigenerare i report dopo una chiusura:

```powershell
& $py scripts/ms42_plot.py --all
```

Per una cattura temporizzata puoi usare `scripts/ms42_live_capture.py --port COM5 --seconds 60` con lo stesso interprete Python. Lo script invia LIVE e tenta STOP alla fine. Usa `--help` per consultare i parametri.

## Dashboard Wi-Fi e viaggi sulla scheda

Con `esp32s3-ms42-wifi`, leggi la password di **E46-Monitor** dalla console al boot. Connetti il telefono a quella rete, anche se il sistema segnala assenza di Internet, e apri `http://192.168.4.1`. La vista Live mostra l’ultimo dato fresco e fino a dieci minuti di storico. In **Viaggi** puoi scaricare CSV o HTML autonomi.

**Stop** chiude il viaggio dopo l’eventuale transazione in corso, **Avvia** riprende la lettura. **Riprova collegamento** recupera il trasporto. **Riavvia monitor** riavvia la scheda. La registrazione sulla scheda prosegue quando il telefono si scollega. [Conservazione e recupero dei viaggi](ARCHITETTURA.md#api-e-registrazione-wi-fi)

Per provare il browser sul PC, esegui `& $py scripts/ms42_wifi_preview.py` e apri `http://127.0.0.1:8765`. L’anteprima riproduce una cattura locale.

### Aggiornare il firmware via Wi-Fi (OTA)

1. Carica via **USB** la prima build `esp32s3-ms42-wifi` che include l’OTA. Apri la console a **115200 baud** e conserva la chiave mostrata sulla riga `MS42_OTA key=…`. La chiave OTA è separata dalla password di **E46-Monitor** e resta salvata sulla scheda.
2. Per ogni aggiornamento successivo, compila `esp32s3-ms42-wifi`. Su Windows, con i percorsi della sezione [Compilazione e upload](#compilazione-e-upload-windows), esegui `& $py -m platformio run -e esp32s3-ms42-wifi` e prendi `.pio-windows/build/esp32s3-ms42-wifi/firmware.bin`.
3. A vettura ferma, con alimentazione stabile, collegati a **E46-Monitor** e apri `http://192.168.4.1`. Premi **Stop** se l’acquisizione è in corso e attendi la fine del salvataggio.
4. In fondo a **Live**, apri **Aggiorna firmware**, scegli `firmware.bin`, inserisci la chiave OTA e premi **Carica e riavvia**. Dopo il riavvio, ricollegati a **E46-Monitor** e ricarica la pagina.

Il trasferimento scrive nella partizione applicativa inattiva. Se si interrompe prima della verifica, la scheda continua ad avviarsi con la versione precedente. Al primo avvio, il firmware conferma la nuova versione dopo che si sono avviati Wi-Fi e server della dashboard. Se il ripristino automatico fallisce, usa la porta **UART**. [OTA Espressif](https://docs.espressif.com/projects/esp-idf/en/v4.4.8/esp32s3/api-reference/system/ota.html)

## App Android E46 Monitor

La procedura per compilare e installare il debug APK è in [INSTALLAZIONE_APK.md](INSTALLAZIONE_APK.md).

## Test e decodifica senza auto

Su Windows usa `.\scripts\test-msvc.cmd` con Visual Studio C++ Build Tools, CMake e Python 3. Con un compilatore C++17 già nel PATH:

```bash
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host --config Debug
ctest --test-dir build/host -C Debug --output-on-failure
```

La stessa build produce `ms42_decode`, una CLI JSON che accetta il frame esadecimale da 38 byte, senza eco. Esempio su Windows:

```powershell
.\build\host-msvc\ms42_decode.exe 1226A0000000000000005B5C545BB0000015C48FEDA078718000800000000000000008080036
```

[Test, punti di modifica e invarianti](ARCHITETTURA.md#come-modificare-e-verificare)
