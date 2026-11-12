# Prova USB-OTG Host sul banco

Aggiornata l'11 novembre 2026. **Build Windows e upload su COM5 riusciti; stack USB Host avviato, ma la chiavetta USB-C non è stata enumerata (`devices=0`).** La porta dati OTG non è quindi ancora dichiarata funzionante. L'utente ha completato l'installazione degli strumenti Windows dal proprio terminale, superando il precedente blocco di rete dell'ambiente agente.

## Esiti osservati

- Build `esp32s3-usb-probe`: SUCCESS, confermata anche dall'agente dopo l'installazione dell'utente; RAM statica 18716 byte, immagine programma 305797 byte su partizione da 6553600 byte. Il nome N8 nel banner non annulla gli override: l'immagine è generata con `--flash_size 16MB`.
- Upload con esptool 4.5.1: SUCCESS e hash verificati per bootloader, partizioni, boot_app0 e firmware. [Log upload](../logs/usb-probe-upload-2026-11-11.txt).
- Avvio su COM5: `USB_PROBE build=Nov 11 2026 10:08:01`, SDK v4.4.7-dirty, flash 16777216, PSRAM presente 8386279 byte. `USB_HOST_READY` e comando `u` funzionanti.
- Prima lettura e successiva cattura di 55 secondi dopo reset: `devices=0 opened=no connects=0 disconnects=0`, nessun `USB_CONNECTED`. [Prima console](../logs/usb-probe-console-2026-11-11.txt), [boot e osservazione](../logs/usb-probe-reconnect-2026-11-11.txt).
- L'utente indica una chiavetta USB-C diretta. Il log non dimostra che sia avvenuto uno scollegamento/ricollegamento fisico: il test di riconnessione non è superato. Alimentazione/CC della porta e percorso dati rimangono da verificare; nessuna diagnosi di porta guasta è stata fatta.
- Collegata direttamente al PC, Windows riconosce la chiavetta come `USB SanDisk 3.2Gen1 USB Device`, VID/PID **0781:55A9**, driver `usbstor.inf`, stato Avviato; il dispositivo portatile è etichettato `SanDisk 222`. L'utente indica l'unità D:. [Rilevamento Windows](../logs/usb-sandisk-pc-2026-11-11.txt). Nessun file della chiavetta è stato aperto o modificato. Questo riscontro non dimostra la compatibilità a Full Speed con l'ESP32 né l'alimentazione corretta dell'OTG.
- L'utente conferma che le cuffie collegate prima all'OTG **non caricavano**. È un indizio di alimentazione/ruolo USB-C da verificare, non una misura di VBUS né prova di porta guasta. Prima di assegnare pin o modificare il circuito serve identificare la scheda fisica tramite modello, foto o schema e verificare come la porta fornisca i 5 V alla periferica.
- Nuove foto fronte/retro ricevute l'11 novembre: porte marcate `COM` e `USB`; sul retro il ponticello `USB-OTG` appare aperto. Layout compatibile con YD-ESP32-S3, revisione ancora incerta. Vedere [confronto fotografico e fonti](APPUNTI_HARDWARE.md#foto-della-scheda-e-identificazione-provvisoria). La foto rafforza l'ipotesi di alimentazione periferica assente, senza sostituire una misura VBUS o una verifica elettrica del ponticello. Al momento delle foto non era stata eseguita una misura elettrica; i controlli successivi sono riportati sotto.

- Misure successive riferite dall'utente: nessuna continuit? tra le piazzole `USB-OTG` a scheda spenta; alimentando solo COM, 4,6 V sulla piazzola lontana dalle porte e circa 1 V su quella vicina; alimentando solo USB/OTG, rispettivamente 4,6 V e 5 V. [Interpretazione e prossimo controllo hardware](APPUNTI_HARDWARE.md#misure-del-ponticello-riferite-dallutente). La precedente proposta di chiudere il ponticello ? sospesa in attesa di conferma della revisione: l'utente ha richiesto fonti prima di saldare. Fonti e limiti sono raccolti negli appunti hardware; alimentazione sotto carico ed enumerazione rimangono da verificare.

Il primo tentativo `pio run -t upload` chiedeva un ulteriore download di tool-mkspiffs ed è stato interrotto prima della scrittura. L'upload effettivo ha usato esptool già installato, con gli indirizzi definiti dal builder Arduino S3: bootloader 0x0000, partizioni 0x8000, boot_app0 0xe000, app 0x10000. Anche lo script ora usa questo percorso dopo la build, esclusivamente per il profilo S3/16 MB di questo progetto.

## A cosa serve

L'ambiente PlatformIO `esp32s3-usb-probe` compila soltanto [usb_host_probe.cpp](../src/usb_host_probe.cpp). Avvia USB Host con il PHY interno tramite l'API ESP-IDF 4.4.7, gestisce connessione e rimozione e stampa VID/PID, velocità e descrittori su UART0 a 115200 baud. La console rimane sul bridge QinHeng, rilevato su Windows come COM5.

È una prova di enumerazione: il normale protocollo USB scambia richieste standard, ma la prova non monta filesystem, non legge o scrive i file della chiavetta, non invia comandi FTDI e non contiene driver veicolo. Non controlla GPIO VBUS non identificati e non misura tensione o corrente. Una sola periferica direttamente collegata, senza hub, è il caso previsto da questo stack.

Il firmware principale `esp32s3` resta l'ambiente predefinito e mantiene il suo main.cpp. La prova è un firmware separato: quando viene caricato sostituisce temporaneamente quello principale, senza modificarne i sorgenti. Entrambi conservano flash 16 MB, PSRAM OPI e `ARDUINO_USB_CDC_ON_BOOT=0`.

## Preparazione Windows

La copia `.platformio` contiene compilatori `linux_x86_64`; non può essere riutilizzata per una build Windows. Lo [script di preparazione](../scripts/usb-host-probe.ps1) usa `.tools/venv` per Python/PlatformIO, `.platformio-windows` per i pacchetti Windows e `.pio-windows/build` per i nuovi artefatti. La prima esecuzione richiede accesso a Internet. Non modifica le directory Linux e ripristina le variabili d'ambiente del terminale al termine.

Da PowerShell nella radice del progetto, solo preparazione e compilazione:

```powershell
.\scripts\usb-host-probe.ps1
```

Per compilare e caricare la prova, con la console COM5 chiusa:

```powershell
.\scripts\usb-host-probe.ps1 -Upload -Port COM5
```

Lo script interrompe il lavoro al fallimento di installazione o build; non tenta upload di un binario non compilato. Se PowerShell blocca lo script per la policy locale, usare in un terminale proprio una policy limitata a quel processo secondo le regole del PC, senza cambiare quella di sistema.

## Collegamento e risultato da cercare

1. PC sulla porta USB-UART/COM5. La porta OTG ospita la periferica di prova, non un secondo collegamento al PC. Per ora il cavo BMW resta scollegato dalla vettura.
2. Dopo l'upload, aprire COM5 a 115200 baud con un monitor seriale. Il banner deve iniziare con `USB_PROBE`, non con le pagine `PAGE` del firmware precedente.
3. `USB_HOST_READY` conferma solo l'avvio dello stack. Il messaggio seguente, con gli identificativi effettivi, costituisce l'evidenza della connessione dati:

```text
USB_CONNECTED address=... vid=.... pid=.... class=..
USB_INFO speed=... configuration=... ep0_packet=...
```

4. `USB_STATUS` ricompare ogni 3 secondi; il comando console `u` lo richiede subito. `devices=0` non significa porta guasta: vanno distinti alimentazione, cavo/adattatore dati, periferica e limiti dello stack.
5. Scollegare e ricollegare solo la periferica OTG: devono apparire `USB_DISCONNECTED` e un nuovo `USB_CONNECTED`, senza riavvio dell'ESP32. Registrare questi esiti prima di dichiarare verificata anche la riconnessione.

Il riconoscimento prova alimentazione sufficiente per quella prova e scambio dei descrittori sul percorso dati; non certifica tensione, corrente massima, protezioni, stabilità prolungata o trasferimenti bulk. La sola ricarica delle cuffie non prova l'enumerazione.

## Relazione con il collegamento alla vettura

**Il ruolo USB Host servirà anche per il cavo BMW**, perché l'ESP32 dovrà pilotare il FT232R attraverso la porta OTG. Questo firmware di prova non è il driver finale: dopo l'enumerazione del cavo servono richieste vendor FTDI, seriale/bulk e gestione dei byte di stato, quindi inizializzazione K-line e protocollo effettivamente supportato dalla MS42.

Un dispositivo `0403:6001` viene segnalato come corrispondente all'ID FT232R riportato nel progetto, senza dichiarare funzionante la comunicazione diagnostica. Una chiavetta riconosciuta non prova la compatibilità del cavo BMW. L'integrazione finale potrà riutilizzare il meccanismo host, mentre i dettagli di sviluppo rimangono nella [roadmap](../ROADMAP.md).

## Ripristino del firmware principale

```powershell
.\scripts\usb-host-probe.ps1 -RestoreMain -Upload -Port COM5
```

Prima delle modifiche è stato creato e verificato il [backup locale](../backups/usb-host-before-2026-11-11.zip), con percorsi relativi, documenti, configurazione, main.cpp e binari presenti nella build precedente. I binari sono quelli trovati su disco, non una lettura della flash precedente. Sulla scheda è ora caricato il probe; per tornare alle pagine usare il comando di ripristino sopra.

Fonti: [USB Host ESP-IDF 4.4.7](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32s3/api-reference/peripherals/usb_host.html), API verificate anche negli header locali del framework; directory PlatformIO [core_dir](https://docs.platformio.org/en/latest/projectconf/sections/platformio/options/directory/core_dir.html) e [build_dir](https://docs.platformio.org/en/latest/projectconf/sections/platformio/options/directory/build_dir.html).
