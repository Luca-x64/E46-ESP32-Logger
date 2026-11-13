# Architettura e funzionamento del firmware

Ambito: firmware principale `src/main.cpp` e CarCore, riscontrati l'11 novembre 2026. Il [monitor MS42](MS42_MONITOR.md) integra ora USB FTDI/DS2 in un ambiente esplicito dello stesso main e aggiorna Store. Il [probe DS2](MS42_DS2_PROBE.md) resta separato. Le sezioni ISO 9141/GPIO sotto descrivono il percorso del main predefinito. Stato delle prove al 12 novembre nel documento collegato sotto. Questo documento riunisce le spiegazioni precedenti di main.cpp, KLine.h e CarCore.h e i dettagli tecnici dell'handoff. Per prove storiche e limiti hardware vedere [Stato ed evidenze](STATO_E_VERIFICHE.md); per l'uso pratico vedere [Guida utente](GUIDA_UTENTE.md).

## Mappa del codice

| File | Responsabilità |
|---|---|
| [main.cpp](../src/main.cpp) | Adattatori ESP32, avvio e loop, ricezione bus, console |
| [ms42_commands.h](../include/ms42_commands.h) | Parser console condiviso da probe e monitor; non invia richieste |
| [KLine.h](../lib/CarCore/KLine.h) | Macchina a stati ISO 9141-2, richieste e risposte sopra KWire |
| [CarCore.h](../lib/CarCore/CarCore.h) | Modello dati, conversioni PID, parser e regole, navigazione e Renderer |
| [config.h](../include/config.h) | Abilitazioni, GPIO, velocità e tempi |
| [local_config.example.h](../include/local_config.example.h) | Modello per eventuale configurazione locale UART/transceiver |
| [vehicle_profile.h](../include/vehicle_profile.h) | Regole cruise/tasti vuote e tabella CAN vuota |
| [platformio.ini](../platformio.ini) | Target ESP32-S3 N16R8, C++17 e console UART0 |
| [core_tests.cpp](../tests/core_tests.cpp), [CMakeLists.txt](../CMakeLists.txt) | Test host del nucleo con trasporto simulato |

```text
Backend attuale (disabilitato): UART1/GPIO + transceiver esterno
                       ↓ EspKWire : KWire
                    KLine.tick()
                       ↓ isoReply() / decodePid()
                    Store → Page → ConsoleRenderer → UART0/QinHeng → PC

I-bus RX / CAN listen-only → Frame → regole → Navigation
                                    CAN → Store
```

Il main predefinito usa `EspKWire` su UART/GPIO. L'ambiente `esp32s3-ms42-monitor` seleziona invece FTDI/DS2, con gli altri bus disabilitati. `KWire` include operazioni di controllo linea per lo slow init ISO 9141; non è un'interfaccia direttamente intercambiabile con FTDI. Il probe DS2 ha protocollo e macchina a stati propri.

I probe USB rimangono in `src/usb_host_probe.cpp`, escluso dal main. Condividono con il monitor `usb_host_runtime.h`: task per eventi della libreria, loop Arduino per client/trasporto. I probe non accedono a Store; il monitor vi pubblica otto metriche con `Source::Ms42`. Modalità e comandi nella [guida](GUIDA_UTENTE.md).

Il nucleo è header-only e indipendente da Arduino. Il loop applicativo è il solo proprietario di Store e navigazione; i driver ESP-IDF gestiscono internamente le code. Il task USB gestisce gli eventi di libreria; solo il loop aggiorna controller, snapshot e Store.

### Semplificazione del codice — 13 novembre 2026

Probe e monitor usano un solo `ConsoleCommands` per riconoscere righe complete: terminatori CR/LF, overflow e caratteri non stampabili sono gestiti nello stesso punto. Il probe accetta soltanto `Command::Read`; START/LIVE/STOP restano comandi del monitor. La funzione `requestTimingReady()` in `ms42_ds2.h` riunisce i controlli di pausa fra richieste (1000 ms) e quiete RX (300 ms), usati sia all'accettazione sia prima dell'invio; il limite bounded condiviso resta dieci tentativi.

Nel decoder tutti i campi a 16 bit, inclusi gli RPM, usano `readBigEndian16`; nel main l'aggiornamento dei riferimenti temporali del rendering è comune ai due ambienti. L'analisi di trasporto USB, DS2, monitor, CarCore e strumenti PC non ha motivato una fusione dei loro cicli: possiedono risorse, tempi e regole diversi. Cleanup dei trasferimenti asincroni, STOP prima di `schedule()` e invalidazione dei dati restano responsabilità esplicite dei rispettivi livelli. Gli esiti software e i limiti hardware sono nello [stato](STATO_E_VERIFICHE.md#verifiche-software-registrate).

## main.cpp — coordinamento e hardware

`setup()` avvia Serial a 115200, esegue `validateConfig()` ed emette BOOT e CONFIG. I due report usano `Serial.print()` una sola volta: la correzione della sessione precedente evita che CONFIG sia scartato mentre il buffer sta smaltendo BOOT. Se la configurazione è invalida le interfacce non partono; altrimenti vengono inizializzati il pulsante e i bus abilitati.

`loop()` acquisisce il tempo corrente e fa avanzare `diagnostic.tick(now)` se K-line è abilitata. Riceve al massimo 32 messaggi CAN e 64 byte I-bus per iterazione, gestisce gli errori UART, passa i frame a `handleFrame()`, controlla il pulsante e legge fino a otto caratteri console nel main predefinito. `n` avanza pagina; indietro da console è stato rimosso. Il renderer viene chiamato ogni 1000 ms o al cambio pagina, seguito da STATUS e DETAIL. Il loop termina con `delay(1)`. Il monitor USB usa invece il modello pagine descritto sotto.

`EspKWire` usa `HardwareSerial(1)`: durante l'inizializzazione controlla RX/TX come GPIO; poi avvia UART 8N1. È un adattatore per un transceiver esterno, non per USB. `kSettings()` trasferisce al driver i parametri di config.h.

`handleFrame()` esegue cattura opzionale, decoder CAN e regole cruise/tasti. Se OFF e ON coincidono prevale il blocco. I messaggi tasto non impostano il cruise; eventi avanti/indietro ambigui non producono navigazione. La logica esiste, ma tutte le regole del profilo sono vuote.

`ConsoleRenderer` mostra valore, unità, età e sorgente dei dati freschi; distingue `-- (non disponibile)` da `-- (scaduto)`. `emit()` scarta una riga se non entra nel buffer seriale e incrementa `logDropped`. I report iniziali e il logging continuo hanno quindi comportamenti diversi. Serial è instradata su UART0 tramite il bridge USB-UART.

## CarCore.h — dal byte al dato

`Metric` identifica una misura, `Sample` conserva l'ultimo campione e `Store` raccoglie i campioni senza creare uno storico. `decodePid()` converte payload Mode 01: ad esempio `27 10` per PID 0C produce `(0x27 × 256 + 0x10) / 4 = 2500 rpm`; il byte 130 per PID 05 produce `130 − 40 = 90 °C`. Sono formule già presenti nel codice, non parametri proprietari MS42.

`Support` conserva le bitmap dei PID; `pidBytes()` indica la lunghezza dati attesa; `sum()` calcola la somma modulo 256; `isoReply()` controlla il frame diagnostico. `IbusParser` ricompone i frame, `Match` confronta una regola e `CanSignal` converte campi CAN generici. `Navigation`, `Button`, `Page` e `Renderer` separano input, scelta pagina e presentazione.

## Contratti dei dati

`Store` conserva per ogni `Metric`: valore, timestamp a 32 bit, validità e sorgente. `fresh()` usa sottrazione unsigned, valida anche al wrap di `millis()` per gli intervalli brevi utilizzati. Un errore non trasforma una misura in zero: resta l'ultimo campione con timestamp originale, poi viene mostrato scaduto. Non sono accettati NaN/Inf. Il monitor pubblica `Source::Ms42` e invalida questa sorgente su disconnessione/errore. Se più driver scrivono la stessa metrica prevale l'ultimo aggiornamento; un profilo di produzione dovrebbe assegnare una sorgente autorevole o aggiungere arbitraggio esplicito.

`decodePid()` accetta solo payload Mode 01 già estratti e controlla la lunghezza minima. Il driver di trasporto verifica lunghezza esatta, header, sorgente, servizio, PID e checksum. `Source::Sensor` è disponibile per sensori futuri. La tabella completa dei PID è nel [riferimento PID](#pid-diagnostici-implementati).

Non chiamare rapporto lambda la tensione narrowband. Il secondo byte dei PID 14–17 non viene esposto come correttore specifico sonda; sono disponibili separatamente i correttori banco 06–09. Per 24–27 viene usato il rapporto, non la tensione degli ultimi due byte. Mancano la decodifica presenza sonde 13/1D e la mappa fisica banco/sensore: usare i nomi slot fino a verificarla.

`Frame` ospita CAN classico o I-bus completo, massimo 64 byte. Per CAN sono accettati al massimo 8 byte e gli RTR vengono esclusi. Per I-bus `id = source << 8 | destination`; il frame conserva anche header e XOR. Gli offset delle regole non hanno quindi lo stesso significato nei due bus.

## ISO 9141-2

`KLine.h` gestisce la conversazione; `KSettings` raccoglie tempi, indirizzi ed eco; `KWire` espone le operazioni fisiche. `tick(now)` fa avanzare la macchina a stati senza attendere l'intera transazione. `next()` sceglie discovery o prossimo PID supportato; `startRequest()` prepara il frame; `accept()` aggiorna le bitmap oppure chiama `decodePid()` per salvare il campione. È un ciclo di richieste e risposte, non uno stream spontaneo della ECU.

Flusso degli stati:

```text
Disabled
Idle -> Slow -> Sync -> Key1 -> Key2 -> KeyWait -> [AckEcho] -> Address
  -> Ready -> Send -> [Echo] -> Reply -> Ready
errore handshake / 3 transazioni fallite / discovery fallita -> Backoff -> Idle
```

- `begin()` pone TX recessivo alto; l'idle iniziale richiede RX alto continuativamente per 3 s.
- Slow init: indirizzo `0x33`, start + 8 bit LSB first + stop a 200 ms/bit. Si passa poi alla UART 10400 8N1. Un tick oltre 220 ms durante lo slow init provoca abbandono e backoff.
- Sincronismo `55`; sono ammesse coppie keyword `08 08` o `94 94`. Altre keyword causano errore esplicito `unsupportedKeywords`, senza inviare frame ISO 9141 a una sessione potenzialmente KWP.
- Attesa 25 ms, invio complemento di KW2, eventuale eco, verifica complemento dell'indirizzo (`CC` per `33`). Finestra massima dell'invio 50 ms.
- Richiesta fissa: `68 6A <tester F1> 01 <PID> <somma modulo 256>`.
- Risposta attesa: `48 6B <ECU> 41 <PID> <payload> <checksum>`; header e sorgente sono configurabili.
- Con sorgente `-1`, la prima risposta valida a PID 00 seleziona la ECU per l'intera sessione. Specificare la sorgente quando più ECU espongono Mode 01: il primo rispondente potrebbe non essere il motore.
- Eco consumata byte per byte se abilitata; mismatch o timeout causano backoff. Nessuna autodetection dell'eco.
- Spaziatura TX 5 ms, pausa fra richieste 150 ms, risposta massima 400 ms, gap RX 25 ms. La risoluzione dipende dal loop e dal driver UART: misurare sul banco prima del veicolo.
- Discovery segue le bitmap 00/20/40; polling round-robin sui PID selezionati supportati. Se non esiste alcun PID selezionato, PID 00 mantiene attiva la sessione.
- Tre transazioni fallite consecutive provocano riconnessione dopo 10 s. Un errore di discovery provoca backoff immediato. Nessuna ricerca aggressiva di indirizzi/protocolli.
- Risposte negative `7F 01 NRC` valide vengono registrate in `lastNegative` e trattate come fallimento della transazione. Non esiste gestione avanzata response-pending o disabilitazione dinamica dei PID che negano la risposta.

L'inizializzazione è K-only: una ECU che richieda L-line necessita un adattamento esplicito. UART diretta, non comandi AT ELM327. In questo driver ISO non sono implementati fast init, KWP, DS2, servizi diagnostici di scrittura, cancellazione DTC, coding o attuazioni. Una futura classe protocollo deve conservare l'interfaccia verso Store ma avere framing e handshake propri.

## CAN e I-bus

CAN: `twai_driver_install()` con `TWAI_MODE_LISTEN_ONLY`, coda TX lunga zero, coda RX 64. Nessun richiamo a `twai_transmit()`. Supporta bitrate configurati 100/125/250/500/1000 kbit/s. Il decoder `CanSignal` supporta campi interi contigui di 1–4 byte, signed/unsigned, big/little endian e trasformazione lineare. Non interpreta DBC, contatori, checksum applicativi o multiplexing. Introdurre queste verifiche quando richieste dal profilo reale.

I-bus: UART2 tramite ESP-IDF, 9600 8E1, TX non assegnato. Frame `[source, length, destination, payload..., xor]`, totale `length+2`; lunghezza accettata 3–62. XOR dell'intero frame uguale a zero. Timeout di assemblaggio 20 ms, reset a errori UART e overflow. I timestamp sono di elaborazione, non timestamp per-byte hardware; un burst accumulato nel driver può nascondere gap reali. Per catture forensi usare strumentazione dedicata.

Con `rawLog=true`, `capture()` produce questo formato:

```text
RAW <millisecondi> CAN <id_esadecimale> S|E <lunghezza> <byte...>
RAW <millisecondi> IBUS <sorgente_destinazione_hex> S <lunghezza> <frame completo...>
```

`Match` richiede bus, ID, formato, lunghezza minima e confronto `(byte & mask) == expected`; maschera zero o regola disabilitata non corrispondono. Gli offset I-bus includono l'header, quelli CAN si riferiscono al payload. Codifiche che richiedono più condizioni, contatori o checksum applicativi necessitano un decoder dedicato. Non esistono firme BMW già verificate nel profilo.

Mancano il dettaglio `esp_err_t` degli errori di avvio e i contatori overflow TWAI: miglioramenti da valutare dopo il primo collaudo. La lettura di STATUS e DETAIL è descritta nella [guida utente](GUIDA_UTENTE.md#leggere-pagine-e-diagnostica).

## Navigazione e display futuro

`pages[]` contiene sei pagine con quattro metriche ciascuna:

| Pagina | Metriche |
|---|---|
| Motore | RPM, velocità, carico, MAF |
| Temperature | Liquido, aria aspirata, olio, ambiente |
| Sonde O2 tensione | Tensioni O2 slot 1–4 |
| Lambda wideband | Rapporti wideband slot 1–4 |
| Correttori | STFT/LTFT banchi 1 e 2 |
| Impianto | Tensione ECU, RPM, liquido, aria aspirata |

Le pagine non si adattano ai PID disponibili e non modificano il polling. Non esiste una funzione che sospenda le richieste della pagina o il display.

`Renderer` riceve pagina, store e tempo corrente. La console è il solo renderer del firmware. La dashboard PC calcola ora la marcia con `scripts/ms42_gear.py`, condiviso con il registratore CSV, usando i dati già ricevuti. OLED/LCD, indicatore fisico e LED non sono implementati; le decisioni future sono nella [roadmap](STATO_E_VERIFICHE.md#prossimi-passi).

Pulsante locale attivo basso con pull-up: `DisplayUi::ForwardButton` applica antirimbalzo configurabile, un solo evento per pressione e riarmo dopo rilascio. Premuto all'avvio non genera un evento. `n` avanza dalla console UART0 senza inviare alcun messaggio all'auto; nessun comando indietro.

### Modello pagine e digit del monitor MS42

`config/display.json` è validato da `scripts/display_config.py`, letto dalla dashboard e compilato in `include/display_config_generated.h` dal pre-build PlatformIO (anche CMake lo rigenera). Il generatore importa dal modulo PC `ms42_gear.py` i parametri geometrici e di conferma: il port C++ non mantiene una seconda tabella di calibrazione indipendente. Il profilo GPIO blocca memoria, strapping, USB, console, RGB, pin invalidi e sovrapposti.

`DisplayUi::Model` in `include/display_ui.h` conserva la pagina, aggiorna stima e valori dallo snapshot MS42, invalida per scadenza/epoch USB e produce `PageView`. Nessun accesso a bus o GPIO nella logica pura. `Renderer::present(PageView)` è il punto d'integrazione per un futuro display pagine, registrabile via `Ms42App::setPageRenderer`. La presentazione seriale comunica `UI_STATE` e i dati compatti esistenti; la dashboard seleziona per ID e controlla l'hash della configurazione. Nessuna eco di comandi fra PC e MCU: N invia `n`, la pagina cambia sull'MCU e il successivo stato aggiorna il PC.

Il driver digit in `ms42_monitor_app.h` usa la stima locale e scrive soltanto quando cambia il carattere, spegnendo i segmenti prima di applicare la nuova maschera. Segmenti a..g e anodo/catodo sono configurabili; nel profilo corrente 5161BS ad anodo comune, GPIO13/14/10/9/3/12/11 e sette resistenze esterne. GPIO3 e ammesso solo per il segmento e, dopo verifica del suo ruolo JTAG e lettura STRAP_JTAG_SEL=0 sulla scheda; GPIO46 resta escluso. `-` indica dato non determinabile; non implementa N/R. Il PC usa direttamente gear pubblicato nello stato MCU quando disponibile, con scadenza e controllo 0..5; conserva la stima locale solo per demo e vecchi firmware. Il CSV continua a ricalcolare dai frame grezzi. Il CMD segue il digit con la latenza della consegna seriale, senza una seconda conferma indipendente.

Sul PC `display_output.py` costruisce un modello con celle (valore o `None`, unità, precisione, nota), presentato da `ConsolePageRenderer` o `JsonPageRenderer`. Campi LTFT sono forzati indisponibili, anche se una riga console contiene chiavi omonime: non esiste una mappatura nel blocco MS42 corrente. Cambiare pagina/layout non cambia acquisizione, intervallo o contenuto dei log.

Volante: stato cruise inizialmente sconosciuto. Solo un match esplicito `cruiseOff`, recente entro 500 ms, abilita il cambio pagina. Cruise abilitato, anche in standby, o match ambiguo deve bloccare. Il codice applica il blocco ai match ON; la semantica reale dello standby deve ancora essere identificata nel profilo vettura. Le regole tasti non modificano lo stato cruise. Una pressione ripetuta produce un evento; un messaggio di rilascio o silenzio oltre 250 ms riarma il tasto. Calibrare quest'ultimo intervallo sul periodo reale dei messaggi per non interpretare una pressione lunga come più pressioni.

Le regole attuali confrontano un byte mascherato e non validano contatori/freschezza interni al payload. Per impieghi reali associare una fonte cruise verificata, una frequenza osservata e un decoder adeguato. Non presumere che i pulsanti cruise siano sull'I-bus: potrebbero usare un collegamento dedicato. Il firmware non trasmette né sopprime comandi OEM per ottenere navigazione.

## Configurazione e impostazioni conservative

Le tre interfacce veicolo partono disabilitate e i loro GPIO restano `-1`. Il pulsante è ora GPIO4; nel monitor USB è abilitato anche il digit sui GPIO5..11. Questa configurazione conserva il percorso FT232R USB-OTG senza GPIO UART per la diagnostica. `local_config.h` riguarda interfacce veicolo GPIO e transceiver esterni con schema verificato. Pagine, pulsante e digit sono in `config/display.json`, il resto in `config.h`, il profilo veicolo in `vehicle_profile.h`. La configurazione MCU richiede ricompilazione.

| Parametro | Significato nel codice |
|---|---|
| `CAR_ENABLE_CAN`, `CAR_ENABLE_KLINE`, `CAR_ENABLE_IBUS` | Abilitazioni dei backend GPIO, tutte false |
| `CAR_CAN_RX`, `CAR_CAN_TX` | Pin verso transceiver CAN; il driver richiede entrambi anche in listen-only |
| `CAR_K_RX`, `CAR_K_TX` | Pin verso transceiver diagnostico UART, non verso il cavo USB |
| `CAR_IBUS_RX` | Ricezione bus abitacolo, nessun TX assegnato |
| `button.gpio` in `config/display.json` | Pulsante attivo basso su GPIO4; -1 lo disabilita |
| `canBitrate` | Default 500000, ipotesi non verificata sulla vettura |
| `kEcho`, `ecuSource` | Eco abilitata; -1 seleziona la prima ECU con risposta PID 00 valida |
| `pollMs` | 150 ms dopo la transazione; non è una frequenza per ciascuna misura |
| `staleMs`, `renderMs` | Scadenza 10000 ms nel main predefinito, 3000 ms nel monitor MS42; console 1000 ms |
| `cruiseFreshMs`, `wheelReleaseMs`, `debounceMs` | Stato cruise 500 ms, riarmo per silenzio oltre 250 ms, debounce pulsante 35 ms |
| `rawLog` | Cattura frame sulla console, false per default |

`validateConfig()` rifiuta GPIO duplicati, non validi e un insieme conservativo di pin USB (19/20), strapping (0/3/45/46), memoria (26–37), console (43/44) e RGB (48); include i sette segmenti del digit nel controllo delle collisioni. Per il cablaggio confermato esiste una sola eccezione: segmento e del digit su GPIO3; nessuna eccezione per pulsante o bus veicolo. Richiede inoltre `pollMs >= 55` e spaziatura TX fra 5 e 20 ms. Questi controlli non certificano pinout o tempi compatibili con la MS42. EN/STB dei transceiver, inversione elettrica, alimentazione e protezioni richiedono una definizione hardware separata; non esistono driver per il loro controllo.

## Limiti e punti di estensione

Il trasporto UART e il parser ISO del main non implementano DS2, KWP2000, ISO-TP/OBD su CAN, CAN FD, coding, cancellazione DTC o attuazioni. `Source::Sensor` e `Renderer` sono punti di estensione, non driver già disponibili. La lista di polling è indipendente dalla pagina e non ha priorità o frequenze per singola misura.

Per verificare cambiamenti al nucleo si usa la suite host, con stimoli validi, corrotti, limiti, timeout e dati scaduti. La build target verifica anche gli adattatori Arduino/ESP-IDF; soltanto prove hardware separate possono validare trasporto, tempi e vettura. Le verifiche storiche sono registrate in [Stato ed evidenze](STATO_E_VERIFICHE.md), senza attribuirle a questo riordino.

Riferimenti tecnici già citati nei documenti originali, conservati senza nuova verifica esterna: [Espressif TWAI](https://docs.espressif.com/projects/esp-idf/en/v5.1/esp32s3/api-reference/peripherals/twai.html), [Obduino, sequenza ISO 9141](https://github.com/Magister54/opengauge/blob/master/obduino/obduino.pde), [ELMduino, catalogo OBD](https://github.com/PowerBroker2/ELMduino/blob/master/src/ELMduino.cpp), [implementazione I-bus](https://github.com/the-vty/bmw-ibus-bluetooth/blob/master/firmware/ibus.c). Non certificano la compatibilità con la vettura. Le fonti della ricerca su tempi K-line e DS2 rimangono nel [riferimento tempi](#tempi-di-lettura-k-line-e-possibilità-ds2).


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

- [CarCore.h, funzione decodePid()](../lib/CarCore/CarCore.h): associazione PID, misura e conversione implementata.
- [KLine.h, lista pids e funzione next()](../lib/CarCore/KLine.h): parametri interrogati e scoperta dei PID supportati.
- [Architettura, contratti dei dati](ARCHITETTURA.md#contratti-dei-dati): limiti di interpretazione delle sonde e delle misure.

## Tempi di lettura K-line e possibilità DS2

Nel main ISO 9141 i 150 ms sono una pausa configurabile dopo la transazione, non un limite dimostrato della MS42. Anche il minimo di 55 ms accettato dalla validazione non certifica la compatibilità sulla vettura. Il [datasheet ELM327, PP 1D, pagina 73](https://www.elmelectronics.com/wp-content/uploads/2017/01/ELM327DS.pdf) riporta una pausa P3 normalmente di circa 59 ms: riferimento di implementazione, non durata totale della nostra lettura.

Il probe DS2 separato legge più dati nella stessa risposta; usa limiti propri descritti nella [specifica](MS42_DS2_PROBE.md). Non modifica `pollMs` del main. Il vecchio appunto “DS2 non implementato” è superato.

Fonti della ricerca precedente, conservate senza nuova verifica esterna in questo riordino:

- [Definizione MS42 ALDLdroid](https://github.com/ChrisHolmgaard/ALDLdroid/blob/main/BMW%20MS42%20-%20standard.adx): origine della mappa analogica usata dal decoder; non prova di ogni sensore della vettura.
- [Logger.S](https://www.ms4x.net/index.php?title=Logger.S): dichiara fino a 33 Hz su MS42/MS43 nelle proprie configurazioni. Non è una prestazione raggiunta qui e non si ottiene impostando `pollMs=30`.
- [MS4X TunerPro](https://ms4x.net/index.php?title=TunerPro_Data_Logging): descrive condizioni per il cambio baud prima dell'avviamento. Il nostro probe resta a 9600 baud e non invia quel comando.

La frequenza interna di aggiornamento dei sensori non si deduce dalla sola frequenza delle risposte. Le prove al minimo sono registrate nello [stato corrente](STATO_E_VERIFICHE.md); il confronto INPA resta rinviato.
