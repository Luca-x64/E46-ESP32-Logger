# Stato ed evidenze

Documento aggiornato al 20 novembre 2026; upload e controllo passivo del 14 novembre documentati sotto; prova su strada documentata: guida dell'utente, 928 campioni tra le 21:18:54 e le 21:34:28 locali. Test software e riscontri hardware sono distinti nelle sezioni sotto.

## App Android e recupero automatico MS42, 20 novembre

Il target `esp32s3-ms42-wifi` avvia le letture appena il FTDI è pronto, registra localmente e gestisce il recupero ECU e USB. I comandi manuali sono disponibili nel browser e nell’app. L’app aggiunge preset persistenti, sincronizzazione riprendibile, esportazioni offline e diagnostica. [Build e uso](GUIDA_UTENTE.md#app-android-e46-monitor).

Verifiche offline su Windows: entrambi i target MS42 compilati, nove suite CTest passate e replay dei comandi di recupero con cambio di sessione e conservazione dei viaggi. Mancano la build e le prove Android perché il toolchain non è installato e i server di download sono irraggiungibili dall’ambiente. L’ESP32 non compare tra le porte seriali disponibili. Restano upload, prove di condivisione su telefono e ciclo completo sulla vettura con i cavi collegati e l’app inizialmente chiusa.

## Dashboard Wi-Fi MS42, 18 novembre

Il target `esp32s3-ms42-wifi` integra la dashboard E46-Monitor, i comandi Avvia/Stop, dieci minuti di storico e l'archivio LittleFS, consultabile dalla pagina Viaggi. [Istruzioni e anteprima](GUIDA_UTENTE.md#dashboard-wi-fi-e-viaggi-sulla-scheda).

Verifiche offline su Windows: nove suite CTest, build di entrambi i target MS42 e anteprima a 390 e 360 px con la cattura da 60 frame. Due client simultanei hanno verificato acquisizione condivisa, scadenza dei valori durante la disconnessione, riconnessione e recupero. I file CSV e HTML sono stati scaricati dal browser. Il report HTML si è aperto con la rete disabilitata. La suite C++ simula Stop durante la risposta, perdita del cavo, errori di scrittura, record troncati, spazio esaurito e rotazione.

La scheda non era disponibile sulla porta USB. Restano il caricamento e il collaudo sulla scheda di Wi-Fi e USB Host insieme, riconnessione del telefono durante un viaggio e recupero dopo spegnimento.

## Temperature MS42, 16 novembre: pagina aggiornata, non caricata

Ricontrollati online richiesta, offset e conversioni della definizione ADX: acqua motore, olio e acqua uscita radiatore sono già distinti e corretti rispetto alla fonte nel decoder C++ e nel registratore Python. [Tabella con indici dati/frame e limiti della verifica](MS42_ANALOG_DECODING.md#ricontrollo-online-delle-temperature--16-novembre-2026). Le due temperature acqua erano già in console, riepilogo, CSV e grafici. Aggiunta l'uscita radiatore anche alla pagina `temperature`; etichette ora `Acqua motore` e `Acqua uscita radiatore`. Profilo generato `02aba6c18e22`; olio/radiatore restano non validati sulla vettura. Nessun nuovo polling.

Otto suite CTest superate, inclusi 72 test Python (71 superati, uno POSIX saltato su Windows). Anteprima controllata con quattro temperature distinte e invalidazione alla scadenza. Build `esp32s3-ms42-monitor` riuscita: RAM 20996 byte, programma 337309 byte. **Nessun upload o accesso alla seriale.** Serve ricompilazione/upload per sincronizzare le pagine con l'ESP32; fino ad allora la dashboard può segnalare configurazioni differenti e disabilitare la navigazione remota. La scheda resta alla versione documentata sotto.

## Monitor Linux e report dei viaggi, 14 novembre

Il monitor PC ora supporta tastiera non bloccante Windows/POSIX, ripristino del terminale e launcher `Apri-monitor-MS42.sh`. Su Linux la seriale va scelta con `--port`; `--list-ports` elenca i dispositivi senza aprirli. Installazione e permessi EndeavourOS sono nella [guida](GUIDA_UTENTE.md#avvio-su-linux--endeavouros).

Ogni chiusura di una sessione con campioni genera automaticamente un HTML autonomo, anche dopo errori di collegamento. In `logs/charts/` gli HTML non sono più ignorati da Git. Il report incorpora misure, timestamp, frame grezzi, motivi della stima marcia e metadati; non richiede JSON/CSV esterni né rete. CSV e log restano locali. La generazione avviene dopo STOP e chiusura seriale; eventuali errori del report vengono segnalati senza perdere la registrazione. Una terminazione forzata richiede il recupero manuale con `scripts/ms42_plot.py --all`.

Rigenerato il report della sessione `20261113T201851.107975Z-74af77`: 928 campioni, 23 misure, 934,12 secondi fra primo e ultimo campione. **Verifiche offline su Windows:** 8 suite CTest superate; 66 test Python, 65 superati e uno POSIX reale saltato; sintassi Bash, avvio demo da una cartella diversa e controlli JavaScript dei grafici, filtri ed esportazione JSON superati. Test aggiunti per report automatici, sessioni vuote/distinte, errori, conservazione STOP, escaping dei dati e lettura del solo HTML dopo rimozione dei sorgenti; percorso Linux completo verificato con terminale e seriale simulati. **Nessun upload o accesso alla seriale reale. Avvio su EndeavourOS, terminale POSIX reale e collegamento USB Linux ancora da collaudare sul PC Linux.**

## Identità e percorso scelto

- Vettura dichiarata: BMW E46 320i berlina prerestyling del 2000, 2.0 M52TUB20 da 150 CV, DME MS42, cambio manuale Getrag S5D 250G confermato dall'utente. Non usare schede della 320i 2.2 M54 da 170 CV come identificazione della vettura.
- Scheda: ESP32-S3 N16R8, flash 16 MB e PSRAM OPI 8 MB. Layout compatibile con YD-ESP32-S3; produttore e revisione PCB non confermati.
- PC a batteria -> porta COM / bridge QinHeng, osservato come COM5. Porta USB/OTG -> stesso cavo BMW USB-K+DCAN FT232R -> adattatore a 20 poli nel cofano, già usato con INPA secondo l'utente.
- FTDI enumerato come `0403:6001`, `bcdDevice=0600`. L'utente riferisce chiusura del ponte USB-OTG e funzionamento SanDisk; questo non certifica lo schema elettrico dell'intero montaggio.

## Prova su strada e correzione marcia, 13 novembre

**Riscontro dell'utente:** pagine/pulsante e sistema funzionano; la marcia compare soprattutto rilasciando l'acceleratore con rapporto ancora inserito, sparisce accelerando e la prima quasi non compare. Non si trattava di cambio in folle. Sessione `logs/realtime/20261113T201851.107975Z-74af77`, chiusa con STOP confermato: 928 frame validi, massimo 4310 rpm e 64 km/h. I 928 valori marcia trasmessi dall'ESP32 coincidono con il vecchio calcolo CSV: il problema è presente nella stima, non soltanto nella visualizzazione PC. La prova non è una validazione strumentale di ogni sensore.

**Implementato e verificato offline, non ancora caricato:** `acceleration_interval_v2` mantiene ruote da 17″, differenziale e rapporti Getrag invariati. Soglia ridotta da 8 a 5 km/h, margine assoluto di 1 km/h aggiunto al 6%, finestra sui giri precedenti solo durante accelerazioni moderate (massimo 20%, campione entro 1,5 s e velocità non in calo oltre 1 km/h). È un modello di incertezza compatibile con il ritardo osservato, non una misura della latenza ECU. Restano due conferme, invalidazione per dati scaduti/disconnessione e rifiuto delle ambiguità; nessuna R/N e nessun nuovo polling. Il formato velocità è quello della [definizione ADX di riferimento](https://github.com/ChrisHolmgaard/ALDLdroid/blob/main/BMW%20MS42%20-%20standard.adx): byte intero in km/h, senza scala aggiuntiva.

Replay sugli stessi 928 frame: indicazione disponibile in 532 campioni contro 165; prima in 116 contro 12. Con pedale oltre 10%, disponibile in 80 su 138 campioni contro 5. **Sono conteggi di disponibilità, non percentuali di accuratezza:** mancano annotazioni indipendenti delle marce effettive e della frizione. Nessun confronto è presentato come verità misurata. C++ e Python coincidono in tutti i 928 campioni. [Rapporto con hash, esempi grezzi e limiti](evidenze/ms42-marce-strada-2026-11-13.json).

Otto suite CTest superate, 46 test Python e 160 controlli C++ display; regressioni su prima lenta, accelerazione reale, cambio rapporto, ambiguità, gap e perdita dello storico. Build `esp32s3-ms42-monitor` riuscita: RAM 20956 byte, programma 335857 byte, SHA256 `49a603b261665d83caae63bfc0ee981c5293cba5fb136553e731e48d0acfaec1`. **Nessun upload, apertura COM o richiesta all'auto durante questa correzione.** Per aggiornare digit e marcia CMD va caricata la nuova build; poi verificare prima, accelerazione, rilascio e cambiata sulla vettura. Il firmware caricato resta quello indicato sotto.

### Ulteriore stabilizzazione: versione v3, caricata il 14 novembre

La build più recente implementa `tracking_hysteresis_v3`. L'acquisizione di una nuova marcia conserva il margine 6% + 1 km/h e le due conferme della v2. Solo una marcia già confermata può essere mantenuta entro 10% + 1 km/h, purché nessun altro rapporto sia compatibile con la fascia allargata. Dopo un solo campione senza corrispondenza, lasciato vuoto, lo stesso rapporto può ricomparire subito se nuovamente compatibile entro 2,5 s dall'ultima conferma. Due campioni senza corrispondenza, ambiguità, un nuovo rapporto candidato, scadenza, dati invalidi o disconnessione annullano la memoria. Non viene riempito un campione incompatibile soltanto perché prima si conosceva la marcia.

| Replay degli stessi 928 campioni | Marcia disponibile | Percentuale sul totale |
|---|---:|---:|
| Firmware provato su strada | 165 | 17,8% |
| Prima correzione v2 | 532 | 57,3% |
| Correzione v3 attuale | 602 | 64,9% |

La v3 recupera **70 campioni**, senza perdere o cambiare le 532 assegnazioni della v2 su questa registrazione. Dei 326 rimasti vuoti, 194 sono sotto 5 km/h o 600 rpm, 55 attendono conferma e 77 non corrispondono a un rapporto. Sul sottoinsieme di 734 campioni sopra entrambe le soglie, la copertura è **82,0%**. Con pedale oltre 10%: 102/138 contro 80/138 della v2. Il sottoinsieme sopra soglia può comunque contenere frizione premuta o transizioni: non significa che ogni campione debba essere classificato.

**Limiti:** il log usato per valutare il miglioramento è lo stesso che ha guidato lo sviluppo; non è una validazione su una seconda prova indipendente. Le marce reali non sono annotate. Maggiore copertura non dimostra maggiore accuratezza; la fascia di mantenimento più ampia può ritardare la scomparsa durante un disaccoppiamento motore/ruote. Non sono cambiati rapporti, soglie minime, polling o rilevamento retro.

**Verifiche:** 8 suite CTest, 51 test Python e 190 controlli C++ display superati. Replay ESP32/Python identico su tutti i 928 frame. Modello sintetico separato: 490 campioni con marcia nota, tutte le cinque marce, velocità intera e ritardo zero/un campione; 472 assegnazioni, nessuna errata nel modello, zero differenze C++/Python. Coperti mantenimento, rifiuto di acquisire con fascia larga, singolo vuoto, due vuoti, scadenza, ambiguità 4ª/5ª e rollover MCU. Risultati aggiunti al [rapporto esistente](evidenze/ms42-marce-strada-2026-11-13.json), sezione `followup_tracking_v3`.

Build monitor riuscita: RAM 20964 byte, programma 336273 byte, SHA256 `5df651c26478fdee69135d2bd8eb361d0ec14e381c888aed34fc495910d075e6`. **Al termine della verifica del 13 novembre non era stata caricata.** Il 14 novembre la v3 viene ricompilata e caricata, come indicato sotto. Resta necessaria una nuova prova annotata per verificare digit/CMD, accelerazione, rilascio e cambiata.

## Correzione v4 delle perdite in accelerazione, 14 novembre: non caricata

L'utente segnala un miglioramento con la v3, ma ancora scomparse della marcia accelerando. Analizzati i due report del 14 novembre, 207 e 914 campioni; il replay v3 riproduce tutte le stime registrate. Alcuni vuoti seguono aumenti RPM oltre il limite del 20%; altri rimangono appena fuori dalla fascia del tracker anche usando i giri precedenti. Sono osservazioni compatibili con un disallineamento temporale RPM/velocità, non una misura della latenza e non una prova che la frizione fosse sempre innestata.

Implementata `acceleration_tracking_v4` in C++ e Python. Mantiene ruote, rapporti, soglie e conferme v3. Solo se il tracker ordinario non trova alcun rapporto, una marcia già mostrata nel campione precedente può usare lo storico con incremento RPM massimo 35% e velocità strettamente crescente, entro 1,5 s. Può risalire di un ulteriore campione solo se anche quello mostrava la stessa marcia, i giri crescono nei due passaggi (massimo 35% ciascuno, 50% totale), la velocità precedente non diminuisce e lo storico totale resta entro 2,5 s. L'intervallo deve corrispondere esclusivamente alla marcia già confermata; non permette nuove acquisizioni. Motivo CSV: `tracking_acceleration`.

Inoltre, negli aumenti RPM fra 20% e 35% con velocità non in calo, l'intervallo esteso può soltanto **rifiutare un'acquisizione ambigua**: evita che il ritardo della velocità faccia apparire una marcia inferiore in alcuni casi simulati di quarta/quinta. Nessun riempimento a tempo dei vuoti. Restano reset, invalidazione, controllo duplicati e riconferma al cambio rapporto. Nessun nuovo polling ECU.

| Replay | Campioni totali | Marcia disponibile v3 | v4 | Recuperati |
|---|---:|---:|---:|---:|
| 14 novembre, 09:54 locali | 207 | 125 | 128 | 3 |
| 14 novembre, 10:15 locali | 914 | 472 | 478 | 6 |
| 13 novembre, regressione | 928 | 602 | 616 | 14 |

Nessuna assegnazione precedente persa o cambiata nei tre replay. Nei due viaggi nuovi, con pedale oltre 10%, disponibilità 32→33/47 e 57→61/76. C++ e Python coincidono su tutti i 2049 campioni. **Disponibilità non significa accuratezza:** mancano etichette indipendenti di marcia/frizione; i due log nuovi hanno guidato la modifica, il vecchio è solo una regressione. L'estensione dello storico può conservare brevemente una stima durante un disaccoppiamento non distinguibile dai soli RPM/velocità; non elimina tutti i vuoti e richiede una nuova prova annotata.

Modello sintetico aggiuntivo separato: 540 campioni con marcia costante nota, tutte e cinque le marce, velocità quantizzata, aumenti RPM 10/20/30/34% per campione e ritardo velocità zero/mezzo/un campione. La v3 assegna 395 campioni, 8 errati; la v4 ne assegna 388, zero errati in questo modello. Queste prove non certificano cambiata o slittamento reali. I test precedenti su accelerazioni moderate restano attivi. Otto suite CTest superate, 72 test Python (uno POSIX reale saltato su Windows). Coperti anche mancata acquisizione con storico allargato, velocità ferma/in calo, salto RPM, tempi fuori limite, duplicati, reset e rollover MCU.

Build `esp32s3-ms42-monitor` v4 riuscita: RAM 20996 byte, programma 337309 byte, file firmware 337680 byte; SHA256 `4db71d401bd568135d26c5841f4fc0ac4f085ea0b27a9c465c65d71873089560`. Controlli C++ display/pulsante/marcia: 752 superati. **Build non caricata.**

[Rapporto riproducibile con hash degli HTML e campioni recuperati](evidenze/ms42-marce-strada-2026-11-14.json). I tre HTML originali restano invariati. Per ripetere dopo la build host:

```powershell
.\.tools\venv\Scripts\python.exe scripts/ms42_gear_replay.py --cpp build/host-msvc/display_ui_tests.exe --output docs/evidenze/ms42-marce-strada-2026-11-14.json
```

Lo script confronta la v3 dal commit locale `9cb9a42` con il codice corrente. Su Linux usare `python3` e `--cpp build/host/display_ui_tests`. **La scheda mantiene la v3 caricata e verificata sotto; nessuna COM aperta durante questo sviluppo.** La dashboard mostra ancora la stima MCU; il registratore PC usa v4 per le nuove sessioni e ne salva la versione nei metadati.

## Firmware effettivamente caricato

**Build corrente: `esp32s3-ms42-monitor` con stima marcia `tracking_hysteresis_v3`, digit e pulsante GPIO4, caricata il 14 novembre 2026 su COM5.** Compilazione riuscita: RAM 20964 byte, programma 336273 byte, file firmware 336640 byte. SHA256 `f9503d20abe26d7d962cd2842c6665f22d597082e1a9318079fbb2d34f32ef77`. Esptool ha identificato ESP32-S3 revisione v0.2, scritto bootloader/partizioni/applicazione e verificato gli hash; riavvio finale riuscito.

Controllo passivo di otto secondi dopo upload, concluso alle 08:53:03 UTC: otto stati MS42, otto `UI_STATE` con configurazione `74943ac9d8d5` e otto stati FTDI. Firmware attivo, ma in quel controllo collegamento veicolo **`disconnected`, `ready=no`**; `reads=0`, `samples=0`, RX/TX/errori zero. Nessun READ/START/LIVE inviato. COM5 chiusa al termine. Questo verifica upload e console, non l'acquisizione dalla vettura o la marcia su strada. [Hash e console del controllo](evidenze/ms42-upload-2026-11-14.txt). Le funzioni Linux/report HTML sono eseguite sul PC e restano indipendenti dalla flash dell'ESP32.

### Build precedente, 13 novembre

**Build precedente: monitor MS42 con pulsante GPIO4 abilitato e riepilogo PC completo, 13 novembre 2026, COM5.** SHA256 `b9c9ca4c268fe8ee23f96f75282c0fd71b642412e7be5068bb518b9c2e97ffb0`, configurazione `74943ac9d8d5`; scrittura e hash verificati. Digit invariato, input attivo basso GPIO4/GND con pull-up e debounce 35 ms. Il CMD aperto mostra nella stessa finestra un riepilogo fisso dei 22 valori decodificati, marcia e due LTFT indisponibili, e sotto una pagina comandata dal pulsante/N/Spazio. Nessun nuovo polling: aggiunte solo righe console per campi già presenti nello snapshot.

Otto suite CTest superate, **42 test Python e 144 controlli C++ display**. Il nuovo test verifica che tutti i campi del riepilogo restino presenti durante il cambio pagina e vengano invalidati al cambio campione/scadenza. Build: 20932 byte RAM e 335653 byte programma. Launcher aperto, sessione in `logs/realtime/20261113T200109.246472Z-614e90`; ricezione di `UI_STATE` con hash corretto, stato disconnected, reads/samples/RX/TX zero. **Durante la cattura iniziale nessuna pressione fisica era stata osservata; successivamente l'utente ha confermato il funzionamento prima senza auto e poi su strada.** La sessione passiva era stata terminata prima della prova dell'utente; nessun comando diagnostico inviato dall'agente. [Esito](evidenze/ms42-pulsante-pagine-2026-11-13.json), [cattura limitata](evidenze/ms42-pulsante-pagine-2026-11-13.txt), [schermata ricostruita dai dati reali](evidenze/ms42-pulsante-pagine-2026-11-13-schermata.txt). La successiva prova su strada è descritta nella sezione precedente; non certifica la calibrazione dei sensori.

### Prima integrazione digit/PC, ora aggiornata

**Build precedente: `esp32s3-ms42-monitor` con digit integrato, 13 novembre 2026, COM5.** Ripristinata la diagnostica MS42 dopo la demo; in questa prima build pulsante ancora disabilitato, cablaggio digit invariato. SHA256: `c0e18370f1ec49006f6ce00f38fe490e4a76ea924165089b5270bcaceaef6c11`. Upload con verifica hash riuscito. Il monitor trasmette `gear=0..5` nella riga di stato associata al campione: il CMD usa quel valore (0 → `--`) e lo mostra nella testata di ogni pagina, mentre il digit usa 0 → `-`. Il PC non ricalcola la marcia quando riceve questo nuovo protocollo; conserva il calcolo locale per demo e vecchi firmware.

Controllo passivo dopo upload: nove stati in circa nove secondi, `disconnected ready=no reads=0 samples=0 gear=0`, FTDI RX/TX/errori zero. Il cavo FTDI non risultava pronto; nessuna richiesta READ/START/LIVE inviata. Replay delle righe realmente ricevute nella dashboard: configurazione sincronizzata, sorgente marcia MCU e valore non disponibile. COM chiusa al termine. [Console](evidenze/ms42-digit-integrazione-2026-11-13.txt), [risultati](evidenze/ms42-digit-integrazione-2026-11-13.json). Questo verifica caricamento, stato a riposo e ricezione PC, **non la marcia su strada né l'acquisizione dall'auto con la nuova build**.

### Demo digit precedente, completata

**Demo `esp32s3-digit-demo`, caricata e provata il 13 novembre 2026 su COM5, ora sostituita dal monitor.** Prova isolata: 0–9 e `-` ogni 1500 ms, pulsante ignorato e nessun USB Host/FTDI/protocollo veicolo. Scrittura flash e hash verificati da esptool; la cattura successiva contiene 13 simboli in ordine, tutte le cifre più trattino, zero differenze fra maschere/livelli GPIO attesi e riportati. L'utente conferma visivamente tutti i simboli corretti e nessun segmento mancante. [Console](evidenze/5161bs-demo-2026-11-13.txt), [verifica e SHA256](evidenze/5161bs-demo-2026-11-13.json). SHA256 demo: `113fe99402eec7fade2e1aa7a60129affec9121c84a8e8e8bdee599cdc68e9e0`.

Piedinatura effettiva display→GPIO: **7→13, 6→14, 4→10, 2→9, 1→3, 9→12, 10→11**. Comuni 3/8 a 3,3 V e sette resistenze da 330 ohm confermati dall'utente. Il piedino 1 è stato spostato da GPIO46 a GPIO3. Lettura eFuse in sola lettura: `STRAP_JTAG_SEL=0`, nessuna modifica eFuse; eccezione GPIO3 limitata al segmento e. Pulsante disabilitato anche nel profilo monitor (`gpio=-1`). La COM è stata chiusa al termine della cattura; dopo la prova il monitor integrato ha sostituito la demo, come indicato nello stato corrente sopra.

### Precedente firmware MS42 e prove sull'auto

Target **`esp32s3-ms42-monitor`**, integrato in `src/main.cpp`, con otto metriche e modalità continua esplicita `LIVE_MS42`. Upload del 12 novembre verificato (log di upload rimosso nel riordino), poi prova reale di un minuto al minimo: 60 risposte valide, `rx=2580 tx=300`, errori/malformed/dropped zero. STOP accettato, nessun nuovo frame o incremento TX nei cinque secondi di osservazione successivi. Ultimo stato `limit reads=60 samples=60 data=stale mode=bounded`; COM chiusa. L'utente ha chiesto di fermare e spegnere l'auto; confermato che può farlo, spegnimento non ancora osservato.

SHA256 del firmware MS42 caricato il 12 novembre, ora sostituito dalla nuova build integrata: `39cef62fd5cd9f18a9246a35efa2003eb74182511d881cfea4be74b7b3b6b4b6`. Le prove precedenti di READ/START, limite di dieci, STOP pendente e hotplug a riposo appartengono al firmware precedente `6ff180d9c0e067a5ba6726e0955e3ec92c6143c4658d61f63a2991b6d92caf73`, conservato nei log e nelle fixture storiche.

Non è sola enumerazione: il trasporto FTDI è configurato. Nessuna acquisizione al boot o dopo riconnessione; READ richiede un campione, START un ciclo limitato, LIVE un ciclo continuo a circa 1 Hz, STOP blocca i nuovi invii. [Contratto monitor](MS42_MONITOR.md). L'ambiente predefinito `esp32s3` rimane senza USB DS2 e con bus GPIO disabilitati; i probe sono ambienti distinti.

## Implementato e verificato

| Area | Implementazione | Evidenza hardware e limite |
|---|---|---|
| Enumerazione USB | Descrittori e gestione connessione | FTDI riconosciuto; SanDisk funzionante riferita dall'utente dopo ponte. Alcuni avvii post-upload `devices=0`, risolti con riavvio completo; causa non dimostrata |
| FTDI | Configurazione asincrona, bulk IN/OUT, rimozione stati, errori e riconnessione | 8N1 e pacchetti di stato verificati; un hotplug senza reset. Successivamente payload reali IN/OUT con DS2 9600 8E1 |
| Sola enumerazione | Backend FTDI escluso dalla compilazione | Verificata sul banco e stabile dopo collegamento dichiarato all'auto, quadro spento; non è un collaudo elettrico |
| DS2 | Unico comando analogico consentito, eco, framing e XOR | Prima risposta A0 di 38 byte, `tx=5 rx=43`, zero errori; poi seconda lettura e ciclo di dieci |
| RPM / refrigerante | Decoder con layout ADX | Prima cattura 0 rpm / 21 °C confermata dall'utente; seconda 0 rpm / 20,25 °C coincidente fra MCU e decoder offline. Nessun confronto INPA registrato |
| Decoder esteso | Temperature, tensione, STFT, riscaldatori e altri campi ADX | Dieci frame rielaborati offline e successiva lettura live corretta: 23 campi numerici coincidenti con la CLI; non è validazione strumentale dei sensori |
| Main / monitor MS42 | FTDI/DS2, otto metriche, timestamp, scadenza, ciclo limitato e continuo | READ singolo e START con tre letture riusciti; scadenza dopo tre secondi e STOP senza ulteriori invii per sei secondi osservati; otto campi console coerenti con il decoder offline. Un hotplug a riposo riuscito senza ripartenza; poi STOP in transazione, limite completo e dieci campioni al minimo; sulla nuova versione 60 campioni LIVE e STOP |
| Bus GPIO del main predefinito | ISO 9141 UART, parser I-bus, CAN listen-only | Disabilitati; nessuna validazione sulla vettura |

## Letture MS42 e qualità dei dati

**Realtime continuo:** auto collegata e motore al minimo riconfermati dall'utente. Nuovo firmware al boot `idle reads=0 samples=0`, RX/TX zero. LIVE esplicito acquisisce 60 campioni in un minuto: RPM 746–760, velocità zero, refrigerante 58,50–62,25 °C, aria 25,50 °C, tensione ECU 13,663–13,765 V, MAF 3,264–3,472 g/s, STFT B1 circa 2,04–6,21% e B2 3,43–7,47%. Tutti i frame hanno 38 byte, risposta A0 e XOR corretto; CLI, formule Python e console concordano (496 confronti numerici console, incluse ripetizioni). STOP dopo 60 secondi, contatori finali `rx=2580 tx=300`, zero errori e nessun ulteriore invio/frame nei cinque secondi osservati; dato poi scaduto. [Log](../logs/reference/ms42-realtime-20261112-231719.txt), [sessione](evidenze/ms42-realtime-20261112-231719.json), [frame e validazione](evidenze/ms42-realtime-20261112-231719-validation.json). È una prova breve della modalità continua, non uno stress prolungato o calibrazione sensori. STFT non è lambda/AFR. Nessun nuovo comando ECU, richiesta sempre `12050B031F`.

**Robustezza del monitor:** STOP accettato in stato `stopping reads=1`, mentre una transazione era ancora in attesa. La risposta pendente si completa senza altri invii; START consuma solo i nove tentativi residui. Dieci frame positivi totali, `rx=430 tx=50`, errori/malformed/dropped zero. Rifiutati READ, START e STOP/START al limite; nei venti secondi osservati nessun nuovo frame, incremento TX o dato fresco. [Log](../logs/reference/ms42-monitor-robustness-20261112-230334.txt), [frame e controlli](evidenze/ms42-monitor-robustness-20261112-230334.json). Le conversioni dei dieci frame sono coerenti con CLI e calcolo Python; 109 confronti numerici sulle righe console disponibili, comprese ripetizioni. Alcuni marcatori host interrompono righe console nel log: non sono evidenza di perdita UART. L'utente ha chiarito che stava spingendo l'auto fuori dal box: la velocità 0–5 km/h con RPM zero è coerente con lo spostamento, senza costituire una calibrazione della velocità.

**Motore al minimo:** dopo riconnessione USB e avvio confermati dall'utente, nuova connessione `idle`, `reads=0`, RX/TX zero. Dieci risposte positive con eco, 38 byte e XOR valido; console, decoder C++ e formule Python concordano (96 confronti console contando le ripetizioni). RPM 985–1035, velocità 0 km/h, refrigerante 26,25–28,50 °C, aria 21,75 °C, tensione ECU 13,663–13,765 V, MAF 9,236–10,139 g/s, STFT bancate 1/2 circa 0%. L'utente conferma il contagiri intorno a 1000 rpm: riscontro indipendente approssimativo dei giri, non calibrazione. L'aumento del refrigerante e la tensione diversa dal motore spento sono osservazioni coerenti con l'avvio, non misure certificate dei sensori. STFT zero non dimostra lambda=1 né regolazione in ciclo chiuso. Olio e pressione esclusi. Finale `limit reads=10 samples=24`, `rx=430 tx=50`, zero errori; dati scaduti, STOP accettato, COM chiusa. [Log](../logs/reference/ms42-monitor-idle-engine-20261112-231015.txt), [frame e contatori](evidenze/ms42-monitor-idle-engine-20261112-231015.json), [validazione e riscontri utente](evidenze/ms42-monitor-idle-engine-20261112-231015-validation.json). Nessuna modifica o nuovo upload del firmware per queste prove.

**Collaudo del main MS42:** con condizioni riconfermate dall'utente (stesso collegamento, PC a batteria, quadro acceso e motore spento), READ ha prodotto un campione e la console è passata da `fresh` a `stale` dopo 3000 ms. START ha prodotto tre ulteriori campioni; STOP è stato accettato a quattro tentativi totali. Nei sei secondi successivi nessun nuovo frame né incremento TX: finali `rx=172 tx=20`, errori/malformed/dropped zero. Giri 0, refrigerante 21 °C, aria 21,75 °C, tensione riportata ECU 11,420 V. Gli otto campi mostrati sono coerenti con il decoder offline (64 confronti numerici contando le righe ripetute). [quattro frame e risultati](evidenze/ms42-monitor-live-checks-2026-11-12.json). STOP è stato dato dopo la terza risposta del ciclo, non durante un trasferimento in volo.

**Verifica live successiva alla correzione:** un solo comando con stesso collegamento, PC a batteria, quadro acceso e motore spento confermati dall'utente. Risposta A0 di 38 byte con eco; `tx=5 rx=43`, zero errori. RPM 0, refrigerante e aria 21 °C, tensione ECU 11,522 V. Tutti i 23 campi numerici stampati coincidono con la CLI alla precisione della console. [frame, hash del firmware probe e confronto](evidenze/ms42-fixed-live-verification-2026-11-12.json). Questa lettura precede l'upload del nuovo monitor.


Dieci letture a quadro acceso e motore spento: dieci risposte positive, 50 byte TX, 430 RX incluse eco, zero errori, pacchetti malformati o dati persi. Il primo decoder esteso stampava alcuni campi multibyte errati per una collisione con la macro Arduino `word`. I frame grezzi sono integri; usare i [risultati corretti offline](evidenze/ms42-extended-corrected-2026-11-12.json), non le righe derivate coinvolte nel log originale. Dettaglio nel [rapporto della prova](MS42_ANALOG_DECODING.md#dieci-letture-estese--12-novembre-2026).

Nel ciclo: refrigerante e aria 20,25–21 °C, tensione ECU 11,522 V, giri e velocità zero. Temperature olio (18,871 °C) e radiatore (20,25 °C) restano campi candidati. STFT circa 0% indica un integratore, non lambda=1; il blocco non fornisce AFR o tensioni O2. Queste letture storiche a motore spento non validano il comportamento in funzionamento; la successiva prova al minimo è descritta sopra. La tensione ECU non è una misura indipendente ai morsetti.

Pressione olio: nessun campo numerico mappato; dettagli nel [decoder](MS42_ANALOG_DECODING.md#campi-non-disponibili). I LED seriali non attestano la validità dei dati ECU: vedere [hardware](APPUNTI_HARDWARE.md#led-della-scheda).

## Riconnessione USB/OTG del monitor

**Prova completata:** l'utente ha scollegato e ricollegato il solo cavo USB/OTG lasciando COM alimentata e presa a 20 poli invariata, poi ha confermato il gesto. Registrazione passiva, senza comandi seriali: rilevati `USB_DISCONNECTED`, stato `disconnected` e dati `disconnected_or_error`, nuova configurazione FTDI 9600 8E1 e ritorno a `idle ready=yes`. Il contatore cumulativo resta `samples=4`, coerente con l'assenza di reset MCU; il budget della nuova connessione riparte da `reads=0`.

Negli otto secondi successivi al ritorno a READY: `rx=0 tx=0`, errori/malformed/dropped zero, nessun nuovo frame o valore numerico storico ripresentato come corrente. [Log completo](../logs/reference/ms42-monitor-hotplug-20261112-225638.txt), [verifiche e tempi osservati](evidenze/ms42-monitor-hotplug-20261112-225638.json). I dati erano già scaduti prima del gesto; è verificata l'invalidazione dello snapshot e la sua mancata riattivazione alla riconnessione, non una misura della latenza di invalidazione di un campione fresco. È un solo ciclo a riposo, non una prova durante trasferimenti o uno stress test.

Il precedente tentativo passivo di 240 secondi non aveva rilevato il gesto ed era terminato per attesa scaduta; il relativo [esito incompleto](evidenze/ms42-monitor-hotplug-live-2026-11-12.json) resta conservato. La nuova cattura supera quella mancanza di evidenza senza modificarla. Al termine registrazione chiusa e COM libera.

## Verifiche software registrate

**Integrazione auto/PC/digit, 13 novembre:** marcia MCU aggiunta al protocollo di stato, consumata direttamente dalla dashboard e visibile su tutte le pagine. Valori fuori 0..5, assenti dopo rilevazione del nuovo protocollo, scaduti o disconnessi non vengono sostituiti da una stima PC indipendente. Otto suite CTest passate, **41 prove Python**; nuovo test con RPM/velocità volutamente discordanti verifica che il CMD mantenga la stessa marcia del digit, poi invalidi correttamente. Build monitor riuscita: 20924 byte RAM, 334213 byte programma; caricamento e osservazione a riposo descritti sopra. CSV mantiene la stima offline dai frame grezzi, distinta dal valore MCU mostrato in tempo reale. Nessun nuovo comando o polling ECU.

**Cablaggio digit definitivo e demo, 13 novembre:** aggiornati JSON, validatore e profilo C++ al cablaggio riportato sopra; pulsante escluso. Maschere generiche 0–9 per la demo, mentre il monitor continua ad accettare soltanto marce 1–5 e `-`. Otto suite CTest passate, incluse **40 prove Python e 144 controlli C++ display**; verifica esplicita della mappa pin, dell'eccezione limitata GPIO3, del rifiuto GPIO46 e di tutte le cifre. [Simulazione offline riproducibile](evidenze/5161bs-simulazione-2026-11-13.txt): `build/host-msvc/display_ui_tests.exe --simulate`. Build monitor riuscita (20924 byte RAM, 334201 byte programma); build demo riuscita (19060 byte RAM, 279961 byte programma), caricata e provata come descritto sopra. Nessuna nuova richiesta all'auto. L'esito visivo riguarda il digit, non calibra la marcia da RPM/velocità.

**Pagine, pulsante e digit, 13 novembre:** `config/display.json` contiene quattro pagine preconfigurate, layout righe/griglia, GPIO4 con antirimbalzo 35 ms e 5161BS ad anodo comune sui GPIO5..11. Navigazione solo avanti da pulsante o N/Spazio nel CMD; stato MCU sincronizzato periodicamente, profilo diverso segnalato. Introdotti modello pagina e renderer separati, esportazione JSON per anteprime e interfaccia per futuro OLED/TFT; nessun driver per uno schermo pagine specifico. La pagina carburazione ha quattro celle STFT/LTFT B1/B2, con LTFT esplicitamente indisponibili: non sono stati inventati dati né aggiunte richieste diagnostiche.

Calcolo marcia ora anche su ESP32, con parametri generati dagli stessi valori del modulo PC; digit 1–5 o `-`, invalidazione per scadenza/disconnessione e nuova conferma dopo riconnessione. Il pulsante tenuto premuto, anche all'avvio, non ripete. **Otto suite CTest superate**, incluse 39 prove Python e 131 controlli C++ nuovi su pagine, pulsante, marcia e maschere/polarità dei segmenti. Anteprime CMD delle pagine verificate. Compilati `esp32s3` e `esp32s3-ms42-monitor`: monitor 20932 byte RAM, 334153 byte programma. **Nessun upload, COM aperta o comando all'auto; pulsante, digit e stima su strada ancora da verificare.** Il firmware effettivamente caricato resta quello del 12 novembre. [Guida](GUIDA_UTENTE.md#pagine-configurabili-e-pulsante) e [cablaggio](APPUNTI_HARDWARE.md#pulsante-e-digit-5161bs).

**Identificazione corretta, 13 novembre:** vettura 320i 2.0 150 CV M52TU/MS42 con Getrag S5D 250G. Eliminato il riferimento alla scheda M54 170 CV; fonti ora specifiche del cambio. Calcolo aggiornato ai rapporti nominali sopra descritti, foto originale conservata. Retro 4,04 registrata solo come riferimento e nei metadati: nessuna falsa rilevazione R da RPM/velocità.

**Indicatore marcia PC, 13 novembre 2026:** implementato in `scripts/ms42_gear.py`, condiviso da dashboard e registratore. Diametro 634,3 mm e circonferenza non arrotondata `π × diametro`, differenziale 3,45, rapporti nominali Getrag S5D 250G 4,23 / 2,52 / 1,66 / 1,22 / 1,00, dopo la conferma del cambio da parte dell'utente; alternativa da 16″ conservata. Tolleranza 6%, due campioni distinti coerenti, minimo 8 km/h e 600 rpm. Dati scaduti, disconnessione, transizioni o rapporti incompatibili producono `--`. Nei nuovi CSV compaiono stima e motivo; schema sessione 2 con parametri. Nessuna modifica firmware, upload o richiesta ECU aggiuntiva.

Compilazione host e **7 suite CTest superate, inclusi 32 casi Python**. Le simulazioni coprono tutte le marce, velocità quantizzata, rumore RPM, sequenza 1–2–3–4–5–4–3–2–1, conferma senza contare ripetizioni, transizioni, valori invalidi, tempi interrotti/reset e riconnessione, integrazione schermata/CSV. Il replay della cattura reale al minimo non attribuisce alcuna marcia; la demo simulata della terza a 2000 rpm e 42 km/h è verificata. **Nessuna prova su strada della stima:** i log disponibili non contengono guida con giri e velocità entrambi positivi. Soglie e geometria nominale restano da calibrare; folle, frizione e retromarcia non sono identificabili con certezza. [Uso e formula](GUIDA_UTENTE.md#indicatore-della-marcia-stimata).

**Registrazione PC e schermata estesa, 13 novembre 2026:** il launcher apre ora una sessione automatica in `logs/realtime/`. Console grezza, eventi e comandi con timestamp, CSV di 22 valori decodificati e riepilogo finale sono gestiti da `ms42_recording.py`, condiviso con la cattura temporizzata. La dashboard mostra anche aria, tensione, MAF e STFT già ricevuti; nessuna richiesta ECU aggiuntiva e nessuna modifica del periodo di acquisizione. L'apertura resta passiva.

`scripts/test-msvc.cmd`: compilazione C++ e **sette suite CTest superate**, inclusi **21 test Python**. Verificati salvataggio progressivo, input frammentato, checksum e timestamp errati, righe troppo lunghe, duplicati, riconnessione, errori disco, invio STOP anche con registrazione guasta, scrittura seriale parziale, apertura passiva della dashboard con registrazione e chiusura confermata mediante seriale simulata. Verificata anche la gestione di COM non disponibile nella cattura temporizzata.

Replay offline della cattura reale da 60 frame attraverso il nuovo registratore, fornendo blocchi da 17 byte: **60 righe CSV, 1320 confronti numerici con il decoder C++ superati** entro 0,006 (precisione delle diverse uscite CLI), console salvata identica byte per byte. Demo della schermata verificata. Le nuove funzioni PC non sono ancora collaudate live con COM/auto; nessuna porta aperta e nessun comando ECU inviato durante questa modifica.

**Estensione olio, 13 novembre:** `oil_candidate_c` aggiunto alla console del firmware e alla dashboard con etichetta «non validata», scadenza e rifiuto dei valori non finiti. Non viene promosso alla metrica generica Oil in Store. Sette suite superate al momento della modifica; build `esp32s3-ms42-monitor` riuscita, RAM 20780 byte e programma 331309 byte. Nessun upload: per vederlo live nella schermata serve questa build; il CSV può già ricavarlo dal frame grezzo del firmware precedente.

**Refactoring e riordino, 13 novembre:** unificati parser console e controlli temporali, semplificati decoder e rendering ([dettagli](ARCHITETTURA.md#semplificazione-del-codice--13-novembre-2026)). Superati 153 controlli core, 16 FTDI, 990 host/mock, 54 DS2, 61 analogici e 1852 monitor; compilati CLI e tutti e cinque gli ambienti PlatformIO. La build monitor precedente all'aggiunta olio usava 20780 byte RAM e 331245 byte programma. Nessun upload o verifica hardware del refactoring.

Documenti ridotti da 17 a 10, archivio/backup e trascrizione chat rimossi; le dieci immagini sono in `Photo/`, rinominate senza modifiche al contenuto (SHA256 verificati). Ruote da 16″ e 17″ e rapporti sono negli [appunti hardware](APPUNTI_HARDWARE.md#ruote-e-rapporti-della-vettura), con riferimento corrente da 17″.

**Pulizia log:** conservati sei file rappresentativi in `logs/reference/`, hash invariati, e rimossi 37 file di build/upload, attese o verifiche ridondanti. I 14 JSON hardware in `docs/evidenze/` e l'inventario dell'analisi marce restano invariati: i percorsi al loro interno descrivono la posizione precedente alla pulizia. Le fixture dei test sono autonome e non dipendono dalle catture locali. Le nuove sessioni in `logs/realtime/` sono escluse da Git e non vengono eliminate automaticamente.

I precedenti risultati software del 12 novembre restano riepilogati qui: 16 FTDI, 982 host/mock, 47 DS2, 61 analogici, 1852 monitor e 153 core superati; build dei cinque ambienti riuscite, monitor LIVE con RAM 20780 byte e programma 331217 byte. I log software intermedi sono stati eliminati nel riordino. Queste verifiche simulate non attestano livelli elettrici, tempi fisici o comportamento della centralina; le prove hardware effettive sono descritte separatamente sopra.

## Terminale PC compatto

Il [launcher Windows](../Apri-monitor-MS42.cmd) mostra RPM, velocità, acqua, olio candidato, aria, tensione ECU, MAF e STFT, più contatori USB e registrazione. Avvio passivo, LIVE/STOP da tastiera, uscita con conferma STOP. Le estensioni sono verificate con replay e seriale simulata, non ancora sulla vettura.

**Perché mancava il log della guida:** fino a questa modifica `ms42_dashboard.py`, avviato dal CMD, si limitava a visualizzare i dati e non apriva file di registrazione. Il salvataggio esisteva soltanto nello script separato di cattura temporizzata. Ora è automatico anche nella dashboard; i dati della prova precedente non salvati non sono recuperabili da questo programma. [Formato e uso dei log](GUIDA_UTENTE.md#registrazione-automatica-sul-pc).

## Analisi offline di olio e marce — 13 novembre 2026

Richiesta dell'utente: cercare la prova su strada intorno ai 2000 rpm nei log del 12 novembre. Prima della pulizia dei log sono stati controllati 32 file TXT di quella data e tutti i 14 JSON hardware in `docs/evidenze`, validando i frame grezzi da 38 byte (indirizzo, lunghezza, risposta A0 e XOR) prima di estrarre RPM e velocità. I JSON possono duplicare i log: i record non sono sommati come sessioni indipendenti. [Inventario con hash, intervalli e calcoli](evidenze/analisi-log-marce-2026-11-13.json).

| Registrazione | Frame nel log | RPM | Velocità |
|---|---:|---:|---:|
| [Robustezza, 23:03](../logs/reference/ms42-monitor-robustness-20261112-230334.txt) | 10 | 0 | 0–5 km/h |
| [Minimo, 23:10](../logs/reference/ms42-monitor-idle-engine-20261112-231015.txt) | 10 | 985–1035 | 0 km/h |
| [Realtime, 23:17](../logs/reference/ms42-realtime-20261112-231719.txt) | 60 | 746–760 | 0 km/h |

Le altre catture contengono RPM e velocità nulli. **Nessun frame valido disponibile ha contemporaneamente RPM > 0 e velocità > 0.** Il file della prova su strada non è stato individuato in questi dati: sequenza di marce e tempi di cambiata non sono ricostruibili. Questo esito riguarda i file disponibili, non esclude che la prova sia stata eseguita o registrata altrove.

Con i [parametri della foto](APPUNTI_HARDWARE.md#ruote-e-rapporti-della-vettura), riferimento 225/45 R17, circonferenza 1993 mm e differenziale 3,45, si ottiene il seguente confronto **puramente simulato**, senza slittamento:

| Marcia | Rapporto | Velocità teorica a 2000 rpm |
|---|---:|---:|
| 1ª | 4,2 | 16,50 km/h |
| 2ª | 2,5 | 27,73 km/h |
| 3ª | 1,7 | 40,78 km/h |
| 4ª | 1,2 | 57,77 km/h |
| 5ª | 1,0 | 69,32 km/h |

Formula: `v = rpm × 60 × circonferenza_mm / (rapporto_marcia × differenziale × 1 000 000)`. Questi numeri non sono le marce osservate durante la prova. Per la ricostruzione servono campioni sincronizzati con timestamp, giri e velocità mentre l'auto è in movimento. Con un campionamento intorno a 1 Hz si possono delimitare intervalli di transizione fra rapporti stabili, non misurare esattamente la durata meccanica di una cambiata; folle/frizione e dati ambigui devono restare non determinabili.

Il campo olio dei 60 campioni realtime restituisce **38,77–41,96 °C**. Confronto su tutti i frame fra decoder C++ e formula offline superato entro 0,0006 °C (precisione della CLI); il primo campione, 38,77 °C, è usato nella demo PC. È coerenza software della conversione candidata, non confronto con un termometro o validazione del sensore sulla vettura.

## Verifiche storiche

| Prova | Evidenza conservata |
|---|---|
| Riconnessione FTDI senza reset | [Log](../logs/reference/ftdi-hotplug-2026-11-12.txt) |
| Prima lettura MS42 | [Frame e risultato](evidenze/ms42-analog-2026-11-12.json) |
| Seconda lettura con decoder RPM/refrigerante | [Rapporto](evidenze/ms42-analog-decoder-live-2026-11-12.json) |
| Dieci letture e correzione estesa | [Log grezzo](../logs/reference/ms42-extended-ten-reads-2026-11-12.txt), [rapporto e risultati corretti](MS42_ANALOG_DECODING.md#dieci-letture-estese--12-novembre-2026) |
| Hotplug monitor senza ripartenza | [Log](../logs/reference/ms42-monitor-hotplug-20261112-225638.txt) |
| STOP pendente e limite di tentativi | [Log](../logs/reference/ms42-monitor-robustness-20261112-230334.txt) |
| Dieci campioni al minimo | [Log](../logs/reference/ms42-monitor-idle-engine-20261112-231015.txt) |
| Sessanta campioni LIVE | [Log](../logs/reference/ms42-realtime-20261112-231719.txt) |

Le prime prove USB restano riepilogate nella [cronologia hardware](APPUNTI_HARDWARE.md#cronologia-usb-host); i relativi log preliminari sono stati rimossi.

## Ricerca e verifiche ancora aperte

La [ricerca offline su O2, lambda e pressostato](MS42_ANALOG_DECODING.md#ricerca-mirata-dei-campi-mancanti--12-novembre-2026) è documentata con fonti e limiti. Non è stata trovata una mappa completa affidabile per aggiungere richieste: la lista consentita resta il solo blocco analogico. I sensori olio/radiatore sono descritti nella documentazione della famiglia MS42; i nostri campi restano candidati sulla specifica vettura.

L’utente non desidera ora la prova di hotplug durante acquisizione. Restano tecnicamente non verificati perdita ECU e hotplug durante acquisizione/configurazione; restano stabilità prolungata e confronto strumentale di temperature, tensione e flusso aria. STOP con transazione pendente, limite massimo e dieci letture al minimo sono ora verificati. INPA resta rinviato dall'utente; pressostato e pressione olio sono esclusi dal lavoro corrente. Riconfermare le condizioni della vettura prima di nuove sessioni. Priorità nella [roadmap](STATO_E_VERIFICHE.md#prossimi-passi).


## Prossimi passi

Priorità: stabilità prolungata e confronto indipendente delle misure; INPA rinviato e hotplug durante acquisizione non richiesto. Nessuna nuova sessione senza riconfermare le condizioni dell’auto.

### Decisioni mantenute

Pressostato e pressione olio esclusi dal lavoro corrente su richiesta dell’utente. Le note di ricerca già raccolte restano storiche; non proseguire la ricerca né aggiungere questi segnali.


- Percorso scelto: cavo BMW FT232R su USB Host, output iniziale PC. ISO 9141 UART è distinto; non serve adattare lo slow init per usare il comando DS2 già verificato.
- I-bus solo in ricezione, dopo interfaccia elettrica e catture reali. CAN fuori dall'MVP; codice esistente listen-only, mappatura BMW assente.
- Alimentazione automotive, sottochiave e sleep da definire per l'installazione. Gli [appunti hardware](APPUNTI_HARDWARE.md) non sono uno schema validato. Nessun acquisto prima di una necessità definita.

### Pagine e comandi

Quattro pagine scelte dall'utente e configurate nel JSON: temperature, olio/marcia, correzioni bancate, tensione/MAF/aria. Pulsante locale e tastiera avanzano soltanto, con ritorno alla prima pagina. Il cambio pagina non sospende le richieste; STOP resta indipendente. Tutti i valori e la marcia usano lo stesso blocco analogico, senza polling aggiuntivo. Il display fisico delle pagine resta da scegliere; il digit marcia 5161BS ha già il driver.

L'utente ha rinviato la navigazione dal volante perché richiede un ricevitore elettrico K-bus, preferendo il pulsante locale. Il vecchio filtro cruise resta nel nucleo GPIO disabilitato e non condiziona il pulsante; non è un requisito della nuova navigazione. Nessun collegamento diretto del bus radio ai GPIO.

### Marcia e LED futuri

Confermato dall'utente: applicare i cinque rapporti Getrag già presenti nel codice; **non implementare per ora la retro**. Ricerca documentata su [radio/K-bus e diagnostica MS42](APPUNTI_HARDWARE.md#retro-dal-connettore-radio-o-dal-collegamento-diagnostico): accesso al K-bus dalla radio possibile sul connettore documentato, presenza del messaggio retro variabile fra E46; ingresso retro della DME documentato, ma servizio/bit DS2 non identificati. Nessuna modifica ai protocolli, nessun collegamento hardware e nessuna richiesta inviata.

Obiettivo aggiornato: **un solo carattere per 1–5 e retro, se rilevabile**, con `-` per dato sconosciuto. Dal CMD è stata rimossa l'indicazione della misura ruote; demo offline verificata. Ricerca online: rapporto nominale R del Getrag S5D 250G 4,04:1, identificazione del cambio confermata dall'utente, e possibile ingresso dall'interruttore retromarcia. Con soli RPM/velocità attuali non è distinguibile in modo affidabile dalla prima. Nessuna rilevazione R implementata o verificata sull'auto; [fonti e progetto](APPUNTI_HARDWARE.md#retromarcia-e-display-a-una-cifra).

Cambio manuale: la stima marcia è implementata nella dashboard, nei CSV e ora sul firmware per il digit 5161BS, con [rapporti e ruote](APPUNTI_HARDWARE.md#ruote-e-rapporti-della-vettura) da 17″, controllo di freschezza, tolleranza e stabilizzazione. Resta da calibrare sulla vettura; arresto e dati incompatibili producono “non determinabile”, mentre giri e velocità non distinguono sempre folle, frizione, retromarcia o slittamento. Digit e funzionamento generale sono stati provati sull'hardware; la correzione marcia successiva alla prova su strada è verificata soltanto offline, come descritto sopra.

LED giri opzionali, non ancora confermati: proposta di circa cinque LED (verde, due gialli, due rossi), soglie configurabili e lampeggio oltre 6000 rpm con isteresi. Definire progressione, comportamento con dati scaduti, frequenza reale disponibile, alimentazione e pilotaggio. Nessun hardware o polling aggiuntivo finché la funzione non viene scelta.
