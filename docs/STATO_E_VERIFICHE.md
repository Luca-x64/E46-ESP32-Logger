# Stato ed evidenze

## Aggiornamento successivo al riordino — Windows e prova OTG

L'11 novembre 2026, nella prosecuzione di questa conversazione, Windows ha rilevato `VID_1A86&PID_55D3`, `USB-Enhanced-SERIAL CH343 (COM5)`. Una lettura a 115200 baud ha mostrato il firmware `Nov 10 2026 20:42:37`, flash `16777216`, `psram=present total=8386279 free=8386035`, CONFIG valido con bus disabilitati e pagine Motore. È una **nuova verifica della console su Windows**, non una nuova compilazione o una prova OTG.

Su richiesta dell'utente è stata predisposta la [prova di enumerazione USB Host](PROVA_USB_OTG.md), separata dal firmware principale. Dopo il primo blocco di rete, l'utente ha installato gli strumenti Windows ed eseguito la build con successo; l'agente ha confermato la build e caricato il firmware su COM5 con esptool 4.5.1, verificando gli hash delle quattro immagini. Il normale target upload PlatformIO è stato interrotto prima della scrittura perché tentava di scaricare un utensile filesystem non necessario; l'upload effettivo ha usato esptool direttamente con i parametri del builder installato.

Verifica hardware del probe: banner `Nov 11 2026 10:08:01`, flash 16777216, PSRAM presente 8386279 byte, `USB_HOST_READY`. Prima lettura e successiva osservazione di 55 secondi dopo reset mostrano `devices=0 opened=no connects=0 disconnects=0`. L'utente indica una chiavetta USB-C diretta: **enumerazione non riuscita, porta dati OTG e riconnessione non ancora verificate**. Log e dettagli nella [prova OTG](PROVA_USB_OTG.md). Nessuna comunicazione con il cavo FTDI o la vettura effettuata.

Controlli della preparazione: parsing PowerShell e filtri dei sorgenti PlatformIO verificati; SHA-256 conferma main.cpp, CarCore, configurazione veicolo, test e LAST_CHAT invariati. Backup e binari precedenti integri. I test host del nucleo non sono stati rieseguiti perché il nucleo non è cambiato.

Controprova periferica sul PC: Windows ha enumerato la chiavetta USB-C come `SanDisk 3.2Gen1`, **VID 0781 / PID 55A9**, con `usbstor.inf` avviato e nome `SanDisk 222` (D: secondo l'utente). Il riconoscimento sul PC è confermato; non è una prova di funzionamento sull'ESP32. Restano da identificare scheda fisica e alimentazione/connessione della sua porta OTG. Log in [Prova USB-OTG](PROVA_USB_OTG.md).

L'utente ha inoltre precisato che le cuffie sull'OTG non caricavano. Questo orienta la verifica verso alimentazione/ruolo elettrico della porta USB-C, ma non dimostra assenza di 5 V: VBUS non è stato misurato e lo schema della scheda non è ancora identificato.

Il ruolo host servirà al futuro collegamento FTDI; il probe non realizza quel driver e non comunica con la vettura. I paragrafi sul riordino qui sotto descrivono le verifiche e i file invariati **in quella fase**, prima dell'aggiunta dell'ambiente di prova a platformio.ini.

## Confronto documentale precedente

Confronto documentale e lettura del codice eseguiti l'11 novembre 2026. **Nessuna build, test firmware, upload o prova hardware è stata eseguita durante questo riordino.** Le prove del 10 novembre sono quelle riportate in [LAST_CHAT.md](../LAST_CHAT.md), conservato integralmente come storico.

## Identità e percorso scelto

| Dato | Evidenza e limite |
|---|---|
| BMW E46 320i berlina pre-restyling, anno 2000, M52TUB20, DME MS42 | Dichiarato nel precedente E46-ESP32_CODEX_CONTEXT.md e confermato come contesto dall'utente; non ricavabile dal firmware |
| Cambio manuale | Conferma dell'utente nella sessione codex archiviata |
| ESP32-S3 N16R8, 16 MB flash e 8 MB PSRAM | Identificazione nel contesto precedente; riscontro di boot riportato in LAST_CHAT e profilo coerente in platformio.ini |
| Due porte USB-C: USB-UART e USB-OTG | Descritte nel contesto precedente; stack host avviato; enumerazione e alimentazione OTG ancora da verificare |
| Bridge scheda QinHeng `1a86:55d3` | Storico Linux: driver `cdc_acm`, porta `/dev/ttyACM0`; il nome porta non è una configurazione universale |
| Cavo BMW USB-K+DCAN FT232R `0403:6001` | Identificazione e uso con INPA riportati nel contesto precedente; non era presente nell'ultimo `lsusb` di LAST_CHAT |
| Connettore BMW circolare 20 poli, OBD abitacolo con pin 8 non popolato | Informazioni del contesto, ancora da verificare rispetto a linee esposte dal cavo/adattatore; vedi [appunti hardware](APPUNTI_HARDWARE.md) |

L'MVP scelto è **ESP32-S3 USB-OTG Host → FT232R/cavo BMW → DME MS42**, con output PC su UART0/USB-UART. Il FT232R del cavo e il bridge QinHeng della scheda sono dispositivi distinti. I-bus segue in sola ricezione; CAN è rimandato. Il nome USB-K+DCAN del cavo non dimostra un percorso CAN utilizzabile da questo firmware.

## Riscontro nei file attuali

| Area | Riscontro | Cosa non dimostra |
|---|---|---|
| Memoria/console | [platformio.ini](../platformio.ini): espressif32@6.9.0, C++17, variante esp32-s3-devkitc-1, flash 16MB, default_16MB.csv, qio_opi, BOARD_HAS_PSRAM, CDC_ON_BOOT=0 | La variante generica non verifica il pinout fisico della scheda |
| Avvio | [main.cpp](../src/main.cpp): Serial a 115200, BOOT e CONFIG tramite Serial.print; log continui tramite sink con scarto | Non è un test di allocazione/stress completo della PSRAM |
| K-line | EspKWire usa HardwareSerial(1) e GPIO; [KLine.h](../lib/CarCore/KLine.h) implementa ISO 9141-2 e Mode 01 | Non contiene USB Host FTDI, DS2 o KWP2000; non prova compatibilità con MS42 |
| Configurazione | [config.h](../include/config.h): CAN/K-line/I-bus false, sei GPIO a -1; local_config.h assente nella copia esaminata | Nessun cablaggio veicolo configurato |
| Profilo veicolo | [vehicle_profile.h](../include/vehicle_profile.h): cinque Match vuoti, canSignals di dimensione zero | Nessun riconoscimento reale di cruise/tasti o segnali CAN |
| Nucleo | [CarCore.h](../lib/CarCore/CarCore.h): decoder, freshness, pagine, filtro cruise, pulsante e Renderer | Nessun display, indicatore marcia, LED o sospensione del polling per pagina |
| Test | [core_tests.cpp](../tests/core_tests.cpp), [CMakeLists.txt](../CMakeLists.txt) | Test sintetici del nucleo, non collaudo elettrico o della vettura |

## Verifiche storiche

| Data / fonte | Esito riportato | Ambito |
|---|---|---|
| 3 novembre 2026, precedente docs/LLM_HANDOFF.md nello ZIP | MSVC senza warning, `PASS 153 checks` | Nucleo C++ con stimoli sintetici; dichiarazione storica, non nuova esecuzione |
| 10 novembre 2026, LAST_CHAT | `pio run -e esp32s3` riuscito | Compilazione e linking target Arduino/ESP-IDF |
| 10 novembre 2026, LAST_CHAT | CMake e CTest: 1/1 PASS | Test host; non esegue main.cpp sull'ESP32 |
| 10 novembre 2026, LAST_CHAT | Upload `/dev/ttyACM0`, hash esptool verificati | Bootloader, partizioni e firmware caricati |
| 10 novembre 2026, LAST_CHAT | BOOT/CONFIG e pagine sulla porta QinHeng | Output applicativo UART0 funzionante, correzione newline e report iniziale completate |
| 10 novembre 2026, LAST_CHAT | `flash=16777216 psram=present total=8386279 free=8386035` | Flash da 16 MB e PSRAM inizializzata di circa 8 MiB; il totale riportato non coincide necessariamente con la capacità nominale |

L'ultimo CONFIG storico riporta `valid=yes CAN=disabled KLINE=disabled IBUS=disabled button=-1`. Il monitor inizialmente non interattivo fallì, poi le pagine furono osservate e il boot catturato dopo reset seriale. LAST_CHAT segnala warning di indentazione preesistenti in KLine.h e nei test: la riuscita della build non equivale ad assenza di warning.

**Non risultano verificati con esito positivo:** enumerazione USB-OTG, VBUS/cavo FTDI sull'ESP32, transceiver e cablaggi veicolo, comunicazione K-line con la MS42, I-bus, CAN o display. Nello stack installato sull'altro PC LAST_CHAT trovò API USB Host grezze, senza driver seriale FTDI pronto; questa è un'osservazione su quell'ambiente, non un censimento aggiornato delle librerie disponibili.

## Correzioni rispetto ai documenti precedenti

- Console muta, CDC_ON_BOOT=1 e profilo N8 senza PSRAM nel vecchio contesto sono superati dalla correzione e dalle prove in LAST_CHAT.
- La dicitura storica “ISO 9141/KWP” era imprecisa: il codice contiene solo ISO 9141-2; le keyword non supportate sono rifiutate.
- Vettura e scheda non sono più da scegliere; restano da verificare schema, pinout, linee diagnostiche e protocollo effettivo.
- Il percorso UART/transceiver descrive il backend esistente; il percorso USB-OTG/FTDI descrive l'MVP ancora da completare.
- Il filtro cruise è implementato, ma lo stato standby della vettura non è decodificato. Le future regole devono distinguere cruise disabilitato da semplice regolazione sospesa.
- Il pulsante esistente cambia pagina; la proposta di sospendere display e richieste è una funzione diversa e assente.
- La vecchia affermazione “local_config.h escluso da Git” non è verificabile in questa copia: non sono presenti né `.git` né `.gitignore` alla radice.

## Riordino dell'11 novembre 2026

Prima di sovrascrivere o eliminare documenti è stato creato e verificato byte per byte un [unico ZIP di 13 originali](../archivio/documentazione-originale-2026-11-11.zip), con percorsi relativi. L'[indice archivio](../archivio/README.md) indica dove sono state trasferite le informazioni utili. LAST_CHAT rimane immutato; le istruzioni AGENTS precedenti sono archiviate e il file corrente ne registra la revoca.

Il controllo finale riguarda collegamenti locali, integrità dello ZIP e confronto SHA-256 di sorgenti, configurazioni, test, script e LAST_CHAT con lo stato precedente al riordino. Le fonti web del TLDR sono state conservate, senza ripetere la ricerca esterna.

Esito finale del riordino: **100 collegamenti locali e relative ancore validi**, ZIP di 13 originali integro, tabella PID invariata e fonti TLDR conservate. I **11 file controllati** (sorgenti, configurazioni, test, script e LAST_CHAT) risultano identici tramite SHA-256. I collegamenti dentro lo storico immutabile e lo ZIP non sono stati riscritti. Nessun test firmware è stato rieseguito.
