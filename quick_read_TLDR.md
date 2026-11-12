# E46-ESP32 — lettura rapida

Aggiornato l'11 novembre 2026 confrontando codice e storico. Vettura dichiarata: **BMW E46 320i berlina del 2000, M52TUB20, DME MS42, cambio manuale**. Scheda: **ESP32-S3 N16R8, 16 MB flash e 8 MB PSRAM**.

## Percorso scelto e stato

```text
MVP previsto: DME MS42 ↔ cavo BMW FT232R ↔ USB-OTG Host ESP32-S3
                                                    ↓
                                   UART0 → bridge QinHeng → PC
```

Il backend USB Host FTDI **non è implementato**. Il codice esistente `EspKWire` usa UART1/GPIO e richiederebbe un transceiver K-line esterno: non pilota il cavo USB. Assegnare GPIO non completa il percorso MVP.

Successivamente al riordino è stata aggiunta una [prova USB Host separata](docs/PROVA_USB_OTG.md), selezionabile come `esp32s3-usb-probe`. **Build Windows, upload e avvio host su COM5 verificati l'11 novembre 2026**, ma nessuna periferica enumerata: la chiavetta USB-C indicata dall'utente produce ancora `devices=0`. Il probe è ora caricato sulla scheda; non implementa il driver FTDI e non dimostra il funzionamento del percorso dati OTG.

| Area | Presente nel codice | Stato sulla vettura / priorità |
|---|---|---|
| Console e memoria | UART0, report BOOT/CONFIG, profilo N16R8; `ARDUINO_USB_CDC_ON_BOOT=0` | Verificati nella precedente sessione del 10 novembre, su bridge QinHeng Linux `/dev/ttyACM0` |
| K-line | ISO 9141-2, slow init, letture Mode 01 e polling | Compatibilità MS42 non dimostrata; FTDI, DS2 e KWP2000 assenti |
| I-bus | UART RX-only e parser | Fase successiva; regole volante/cruise vuote |
| CAN | TWAI listen-only e decoder generico | Fuori dall'MVP; nessuna mappatura BMW configurata |
| Pagine e comandi | Sei pagine console, `n`/`p`, logica pulsante e filtro cruise | Display e revisione pagine futuri; nessun GPIO pulsante assegnato |

Tutte le interfacce veicolo sono disabilitate e tutti i GPIO configurabili sono `-1`; non esiste `include/local_config.h` nella copia esaminata. I test host, la build e l'upload riportati nello storico **non sono stati rieseguiti in questo riordino**. Dettagli in [Stato ed evidenze](docs/STATO_E_VERIFICHE.md).

Il cambio pagina dal volante richiede cruise **esplicitamente disabilitato e recente**. Abilitato, anche in standby, sconosciuto, ambiguo o scaduto deve bloccare il cambio. Il nucleo contiene il filtro; il riconoscimento degli stati reali dell'auto è ancora da implementare con regole verificate.

Le pagine saranno ridotte ai dati scelti. Indicatore marcia, display e LED sono futuri; i LED sono opzionali. Un pulsante che sospenda display e richieste della pagina è solo da valutare: oggi cambiare pagina non modifica il polling. Vedi [Roadmap](ROADMAP.md).

## Dove leggere

| Percorso | Responsabilità |
|---|---|
| [main.cpp](src/main.cpp) | Avvio ESP32, adattatori hardware, ciclo applicativo e console |
| [CarCore.h](lib/CarCore/CarCore.h) | Misure, decoder, parser, pagine e navigazione |
| [KLine.h](lib/CarCore/KLine.h) | Sessione ISO 9141-2 sopra l'interfaccia astratta KWire |
| [config.h](include/config.h), [vehicle_profile.h](include/vehicle_profile.h) | Impostazioni e regole vettura |
| [Architettura](docs/ARCHITETTURA.md) | Spiegazione consolidata dei tre file |
| [Guida utente](docs/GUIDA_UTENTE.md) | Compilazione, console e collaudo progressivo |
| [Test host](tests/core_tests.cpp) | Verifica della logica su PC con stimoli sintetici |

## PID diagnostici implementati

I PID identificano i parametri richiesti alla centralina tramite OBD Mode 01. I numeri seguenti sono esadecimali: non sono pin fisici.

| PID | Segnale | Unità |
|---|---|---|
| `0x04` | Carico motore calcolato | % |
| `0x05` | Temperatura liquido refrigerante | °C |
| `0x06` | Correzione carburante breve termine, banco 1 (STFT) | % |
| `0x07` | Correzione carburante lungo termine, banco 1 (LTFT) | % |
| `0x08` | Correzione carburante breve termine, banco 2 (STFT) | % |
| `0x09` | Correzione carburante lungo termine, banco 2 (LTFT) | % |
| `0x0C` | Giri motore | rpm |
| `0x0D` | Velocità veicolo | km/h |
| `0x0F` | Temperatura aria aspirata | °C |
| `0x10` | Portata massica aria (MAF) | g/s |
| `0x14`–`0x17` | Tensione sonde O2, slot 1–4 rispettivamente | V |
| `0x24`–`0x27` | Rapporto di equivalenza sonde wideband, slot 1–4 rispettivamente | Rapporto adimensionale |
| `0x42` | Tensione centralina | V |
| `0x46` | Temperatura ambiente | °C |
| `0x5C` | Temperatura olio motore | °C |

I PID `0x00`, `0x20` e `0x40` servono invece a scoprire i parametri supportati, rispettivamente negli intervalli `0x01`–`0x20`, `0x21`–`0x40` e `0x41`–`0x60`. Le interrogazioni successive avvengono solo se indicate dalla bitmap precedente.

**Implementato nel firmware non significa disponibile sulla tua MS42:** il driver interroga solo i parametri dichiarati supportati dalla centralina. In particolare, temperatura olio e wideband non sono garantite. Gli slot delle sonde non sono ancora associati a banco/sensore fisico verificato. La tensione O2 non viene convertita in rapporto lambda.

Fonti nel progetto:

- [CarCore.h, funzione decodePid()](lib/CarCore/CarCore.h): associazione PID, misura e conversione implementata.
- [KLine.h, lista pids e funzione next()](lib/CarCore/KLine.h): parametri interrogati e scoperta dei PID supportati.
- [Architettura, contratti dei dati](docs/ARCHITETTURA.md#contratti-dei-dati): limiti di interpretazione delle sonde e delle misure.


## Tempi di lettura K-line e possibilità DS2

Ricerca della conversazione precedente, conservata con le fonti originali. Nel riordino dell’11 novembre 2026 non è stata ripetuta la verifica esterna delle fonti; nessuna di queste informazioni costituisce una prova sulla vettura.

La ricerca non ha individuato una specifica BMW che garantisca la pausa minima fra richieste OBD Mode 01 sulla specifica MS42 della vettura. **I 150 ms sono una scelta configurabile del nostro firmware, non un limite dimostrato della centralina.** Sono una pausa dopo la transazione; il tempo totale comprende anche invio e risposta.

| Modalità | Evidenza trovata | Implicazione per il progetto |
|---|---|---|
| OBD ISO 9141-2, attualmente implementato | L’ELM327 usa normalmente una pausa P3 di circa 59 ms prima delle richieste. | È un riferimento per valutare una pausa inferiore a 150 ms, non una garanzia MS42 né una durata totale di lettura. |
| Diagnostica BMW DS2, non implementata | Una definizione pubblica MS42 legge giri, velocità e altre misure nella stessa risposta. | Potrebbe evitare una richiesta distinta per ciascun parametro, ma richiede un driver dedicato e verifiche sulla vettura. |

Fonte per i tempi: [datasheet ELM327, parametro PP 1D, pagina 73](https://www.elmelectronics.com/wp-content/uploads/2017/01/ELM327DS.pdf). Nel codice la validazione accetta `pollMs` da 55 ms, ma questo controllo non certifica la compatibilità della vettura con tale pausa.

### Lettura di più parametri insieme

La [definizione MS42 per ALDLdroid](https://github.com/ChrisHolmgaard/ALDLdroid/blob/main/BMW%20MS42%20-%20standard.adx) usa DS2 a 9600 baud e descrive una risposta analogica che include giri, velocità, temperatura aria aspirata, liquido e tensione. È una fonte di implementazione pubblica, non una validazione del nostro firmware o della specifica versione ECU.

La stessa definizione contiene un campo denominato temperatura olio: è un indizio da verificare, non la conferma che sia una misura reale e utilizzabile sulla vettura, né che sia disponibile tramite il PID OBD `0x5C`.

### Prestazioni dichiarate da altri progetti

[Logger.S](https://www.ms4x.net/index.php?title=Logger.S), basato su ESP32, dichiara acquisizioni fino a 33 Hz su MS42/MS43 e supporta modalità diagnostiche e cambio di baud rate. Questa prestazione riguarda quel sistema e le sue configurazioni: **non si ottiene semplicemente impostando `pollMs=30` nel nostro codice**, né dimostra che tutti i segnali siano aggiornati internamente dalla ECU a quella frequenza.

La [documentazione MS4X per TunerPro](https://ms4x.net/index.php?title=TunerPro_Data_Logging) precisa che le definizioni ad alta velocità richiedono la connessione prima dell’avviamento del motore, perché a motore acceso la ECU blocca il comando di cambio baud rate.

### Conseguenza pratica

La K-line non impone necessariamente una lettura lenta di un parametro alla volta: questa è la modalità implementata oggi con OBD Mode 01. La lettura DS2 a blocchi è una possibilità da approfondire per aggiornare indicatore marcia e display senza dover necessariamente sospendere i dati della pagina.

Prima di implementarla occorre verificare protocollo, versione ECU, significato dei campi e tempi con risposte reali. Nessun driver DS2, cambio baud rate o modifica dei tempi è stato introdotto con questa nota.
