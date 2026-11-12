# Guida utente E46-ESP32

Il risultato disponibile oggi è la console dell'ESP32-S3 con pagine e diagnostica del programma. Le letture dalla vettura tramite il cavo BMW non sono ancora disponibili: il [backend USB Host FTDI manca](STATO_E_VERIFICHE.md). Questa guida descrive come usare la base esistente e preparare verifiche future, senza presentarle come già eseguite.

Per la verifica della porta OTG è disponibile una [prova USB Host separata](PROVA_USB_OTG.md), con istruzioni Windows e ripristino. **Compilata e caricata su COM5**, avvia correttamente lo stack host ma non ha ancora riconosciuto la chiavetta USB-C (`devices=0`). Sulla scheda è ora presente questo probe al posto delle pagine console; il firmware principale resta disponibile per il ripristino.

## Collegamento e configurazione attuali

Il PC usa la porta **USB-UART** della scheda, attraverso il bridge QinHeng e UART0. Nell'ultima prova Linux era `/dev/ttyACM0`; su un altro PC rilevare la porta effettiva, che può essere una COM Windows. La porta USB-OTG è destinata al futuro host del cavo FT232R e richiede ancora verifica di VBUS e collegamento.

[platformio.ini](../platformio.ini) usa `espressif32@6.9.0`, Arduino e variante generica `esp32-s3-devkitc-1`, con override memoria N16R8: flash 16 MB, `default_16MB.csv`, `qio_opi`, `BOARD_HAS_PSRAM`. `ARDUINO_USB_CDC_ON_BOOT=0` mantiene Serial sulla UART0. Il nome generico della board non certifica il suo pinout.

In [config.h](../include/config.h) tutti i bus sono disabilitati e tutti i GPIO configurabili valgono `-1`; `include/local_config.h` è assente nella copia esaminata. Per le prove console e per l'MVP FTDI non occorre assegnare pin UART K-line. Le opzioni GPIO riguardano soltanto l'eventuale backend con transceiver esterno: spiegazione e limiti in [Architettura](ARCHITETTURA.md#configurazione-e-impostazioni-conservative).

Gli [appunti hardware](APPUNTI_HARDWARE.md) raccolgono le informazioni precedenti ancora da verificare. K-line e I-bus sono linee diverse; nessuna delle due va collegata direttamente ai GPIO a 3,3 V. Non è ancora definita né collaudata l'alimentazione automotive del progetto.

## Compilare, caricare e aprire la console

Dalla radice, in un ambiente con PlatformIO e dipendenze installati:

```text
pio run -e esp32s3
pio device list
pio run -e esp32s3 -t upload --upload-port PORTA
pio device monitor -p PORTA -b 115200
```

Sostituire `PORTA` con quella rilevata sul proprio PC; `/dev/ttyACM0` è solo il valore della precedente sessione Linux. Il monitor richiede un terminale interattivo. La directory PlatformIO configurata è `.platformio` locale al progetto. Questi sono comandi riproducibili, non un resoconto di esecuzione dell'11 novembre.

All'avvio BOOT mostra build, SDK, flash e PSRAM; CONFIG mostra validità e interfacce abilitate dalla configurazione. Il report storico riporta flash `16777216`, `psram=present` e totale PSRAM `8386279` byte: circa 8 MiB, senza richiedere uguaglianza esatta alla capacità nominale. Se la memoria non viene riconosciuta, confrontare il profilo con la scheda effettiva prima di procedere.

Con i bus disabilitati le pagine mostrano dati non disponibili. `n` avanza e `p` torna indietro. La logica del pulsante locale è presente ma il suo GPIO è `-1`; non esiste un pulsante di sospensione display/polling.

## Leggere pagine e diagnostica

Il contenuto delle sei pagine è descritto una sola volta in [Architettura](ARCHITETTURA.md#navigazione-e-display-futuro); tutti i PID implementati e i loro limiti sono nel [TLDR](../quick_read_TLDR.md#pid-diagnostici-implementati). Le pagine future saranno ridotte secondo la [roadmap](../ROADMAP.md#pagine).

- `non disponibile`: nessun campione ricevuto.
- `scaduto`: l'ultimo campione è conservato ma ha superato `staleMs` (10 s).
- STATUS `CAN/IBUS=disabled`, `failed`, `on`: rispettivamente disabilitato, avvio fallito, avviato.
- `K=disabled`, `ready`, `reply`, `backoff`: driver disabilitato, pronto, in attesa risposta, in attesa di riconnessione.
- DETAIL mostra sorgente ECU (decimale), keyword e ultimo NRC (esadecimali), errori parser I-bus/UART. I dettagli possono riferirsi a eventi precedenti: non provano una connessione attiva.
- `drop` conta righe scartate dalla console: la cattura è best effort e non lossless.

Quando il trasporto diagnostico sarà operativo, timeout crescenti richiederanno di verificare collegamento, alimentazione ECU, eco e protocollo; `kw` segnalerà keyword non supportate. Misure mancanti possono dipendere dai PID effettivamente esposti dalla ECU. Nessun valore viene inventato per olio o sonde non disponibili.

Il volante non può ancora cambiare pagina perché le regole sono vuote. La navigazione richiede cruise esplicitamente disabilitato e recente; anche lo standby deve risultare bloccante. Pulsante locale e comandi console sono indipendenti dal cruise. La mappatura reale, le ripetizioni e il rilascio restano da verificare sulla vettura.

## Test host separati dal target

Su Windows con MSVC:

```powershell
.\scripts\test-msvc.cmd
```

Lo script contiene un percorso locale di Visual Studio; su altri PC usare Developer Command Prompt o un ambiente CMake con compilatore C++17:

```text
cmake -S . -B build
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

Se `build` proviene dall'altro PC o da un diverso generatore, usare un nuovo nome di cartella per tutti e tre i comandi. I test host verificano il nucleo con dati sintetici e non compilano main.cpp; la build PlatformIO verifica il target; upload e prove elettriche costituiscono verifiche ulteriori. Esiti già riportati: [registro delle verifiche storiche](STATO_E_VERIFICHE.md#verifiche-storiche).

## Preparare il collaudo successivo

L'ordine operativo è nella [roadmap MVP](../ROADMAP.md#mvp--prima-comunicazione-dme-tramite-ftdi): VBUS/USB, enumerazione FTDI senza vettura, implementazione trasporto, prova sul banco e identificazione protocollo, poi prime letture RPM/liquido. Il confronto con INPA va svolto in sessioni separate, evitando due tester contemporanei sulla stessa K-line.

Per I-bus, in una fase successiva, registrare condizioni veicolo e azioni insieme ai frame reali: OFF, standby, regolazione attiva, frenata/ripresa, pressioni e rilasci. `rawLog` può aiutare ma non misura i tempi del bus con precisione hardware; formato e offset dei frame sono in [Architettura](ARCHITETTURA.md#can-e-i-bus). Nessun ID o bit BMW è già pronto nel profilo.
