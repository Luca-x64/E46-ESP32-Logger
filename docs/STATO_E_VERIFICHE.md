# Stato ed evidenze

Riferimento corrente al 12 novembre 2026, dopo verifica live del decoder corretto e integrazione del monitor nel main. Test software e riscontri hardware sono distinti nelle sezioni sotto.

## Identità e percorso scelto

- Vettura dichiarata: BMW E46 320i berlina 2000, M52TUB20, DME MS42, cambio manuale.
- Scheda: ESP32-S3 N16R8, flash 16 MB e PSRAM OPI 8 MB. Layout compatibile con YD-ESP32-S3; produttore e revisione PCB non confermati.
- PC a batteria -> porta COM / bridge QinHeng, osservato come COM5. Porta USB/OTG -> stesso cavo BMW USB-K+DCAN FT232R -> adattatore a 20 poli nel cofano, già usato con INPA secondo l'utente.
- FTDI enumerato come `0403:6001`, `bcdDevice=0600`. L'utente riferisce chiusura del ponte USB-OTG e funzionamento SanDisk; questo non certifica lo schema elettrico dell'intero montaggio.

## Firmware effettivamente caricato

Target **`esp32s3-ms42-monitor`**, integrato in `src/main.cpp`, con otto metriche e modalità continua esplicita `LIVE_MS42`. [Nuovo upload](../logs/ms42-realtime-upload-2026-11-12.txt) verificato, poi prova reale di un minuto al minimo: 60 risposte valide, `rx=2580 tx=300`, errori/malformed/dropped zero. STOP accettato, nessun nuovo frame o incremento TX nei cinque secondi di osservazione successivi. Ultimo stato `limit reads=60 samples=60 data=stale mode=bounded`; COM chiusa. L'utente ha chiesto di fermare e spegnere l'auto; confermato che può farlo, spegnimento non ancora osservato.

SHA256 del firmware caricato: `39cef62fd5cd9f18a9246a35efa2003eb74182511d881cfea4be74b7b3b6b4b6`. Le prove precedenti di READ/START, limite di dieci, STOP pendente e hotplug a riposo appartengono al firmware precedente `6ff180d9c0e067a5ba6726e0955e3ec92c6143c4658d61f63a2991b6d92caf73`, conservato nei log e nelle fixture storiche.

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

**Realtime continuo:** auto collegata e motore al minimo riconfermati dall'utente. Nuovo firmware al boot `idle reads=0 samples=0`, RX/TX zero. LIVE esplicito acquisisce 60 campioni in un minuto: RPM 746–760, velocità zero, refrigerante 58,50–62,25 °C, aria 25,50 °C, tensione ECU 13,663–13,765 V, MAF 3,264–3,472 g/s, STFT B1 circa 2,04–6,21% e B2 3,43–7,47%. Tutti i frame hanno 38 byte, risposta A0 e XOR corretto; CLI, formule Python e console concordano (496 confronti numerici console, incluse ripetizioni). STOP dopo 60 secondi, contatori finali `rx=2580 tx=300`, zero errori e nessun ulteriore invio/frame nei cinque secondi osservati; dato poi scaduto. [Log](../logs/ms42-realtime-20261112-231719.txt), [sessione](../tests/data/ms42-realtime-20261112-231719.json), [frame e validazione](../tests/data/ms42-realtime-20261112-231719-validation.json). È una prova breve della modalità continua, non uno stress prolungato o calibrazione sensori. STFT non è lambda/AFR. Nessun nuovo comando ECU, richiesta sempre `12050B031F`.

**Robustezza del monitor:** STOP accettato in stato `stopping reads=1`, mentre una transazione era ancora in attesa. La risposta pendente si completa senza altri invii; START consuma solo i nove tentativi residui. Dieci frame positivi totali, `rx=430 tx=50`, errori/malformed/dropped zero. Rifiutati READ, START e STOP/START al limite; nei venti secondi osservati nessun nuovo frame, incremento TX o dato fresco. [Log](../logs/ms42-monitor-robustness-20261112-230334.txt), [frame e controlli](../tests/data/ms42-monitor-robustness-20261112-230334.json). Le conversioni dei dieci frame sono coerenti con CLI e calcolo Python; 109 confronti numerici sulle righe console disponibili, comprese ripetizioni. Alcuni marcatori host interrompono righe console nel log: non sono evidenza di perdita UART. L'utente ha chiarito che stava spingendo l'auto fuori dal box: la velocità 0–5 km/h con RPM zero è coerente con lo spostamento, senza costituire una calibrazione della velocità.

**Motore al minimo:** dopo riconnessione USB e avvio confermati dall'utente, nuova connessione `idle`, `reads=0`, RX/TX zero. Dieci risposte positive con eco, 38 byte e XOR valido; console, decoder C++ e formule Python concordano (96 confronti console contando le ripetizioni). RPM 985–1035, velocità 0 km/h, refrigerante 26,25–28,50 °C, aria 21,75 °C, tensione ECU 13,663–13,765 V, MAF 9,236–10,139 g/s, STFT bancate 1/2 circa 0%. L'utente conferma il contagiri intorno a 1000 rpm: riscontro indipendente approssimativo dei giri, non calibrazione. L'aumento del refrigerante e la tensione diversa dal motore spento sono osservazioni coerenti con l'avvio, non misure certificate dei sensori. STFT zero non dimostra lambda=1 né regolazione in ciclo chiuso. Olio e pressione esclusi. Finale `limit reads=10 samples=24`, `rx=430 tx=50`, zero errori; dati scaduti, STOP accettato, COM chiusa. [Log](../logs/ms42-monitor-idle-engine-20261112-231015.txt), [frame e contatori](../tests/data/ms42-monitor-idle-engine-20261112-231015.json), [validazione e riscontri utente](../tests/data/ms42-monitor-idle-engine-20261112-231015-validation.json). Nessuna modifica o nuovo upload del firmware per queste prove.

**Collaudo del main MS42:** con condizioni riconfermate dall'utente (stesso collegamento, PC a batteria, quadro acceso e motore spento), READ ha prodotto un campione e la console è passata da `fresh` a `stale` dopo 3000 ms. START ha prodotto tre ulteriori campioni; STOP è stato accettato a quattro tentativi totali. Nei sei secondi successivi nessun nuovo frame né incremento TX: finali `rx=172 tx=20`, errori/malformed/dropped zero. Giri 0, refrigerante 21 °C, aria 21,75 °C, tensione riportata ECU 11,420 V. Gli otto campi mostrati sono coerenti con il decoder offline (64 confronti numerici contando le righe ripetute). [Log](../logs/ms42-monitor-live-checks-2026-11-12.txt), [quattro frame e risultati](../tests/data/ms42-monitor-live-checks-2026-11-12.json). STOP è stato dato dopo la terza risposta del ciclo, non durante un trasferimento in volo.

**Verifica live successiva alla correzione:** un solo comando con stesso collegamento, PC a batteria, quadro acceso e motore spento confermati dall'utente. Risposta A0 di 38 byte con eco; `tx=5 rx=43`, zero errori. RPM 0, refrigerante e aria 21 °C, tensione ECU 11,522 V. Tutti i 23 campi numerici stampati coincidono con la CLI alla precisione della console. [Log](../logs/ms42-fixed-live-verification-2026-11-12.txt), [frame, hash del firmware probe e confronto](../tests/data/ms42-fixed-live-verification-2026-11-12.json). Questa lettura precede l'upload del nuovo monitor.


Dieci letture a quadro acceso e motore spento: dieci risposte positive, 50 byte TX, 430 RX incluse eco, zero errori, pacchetti malformati o dati persi. Il primo decoder esteso stampava alcuni campi multibyte errati per una collisione con la macro Arduino `word`. I frame grezzi sono integri; usare i [risultati corretti offline](../tests/data/ms42-extended-corrected-2026-11-12.json), non le righe derivate coinvolte nel log originale. Dettaglio nel [rapporto della prova](MS42_EXTENDED_READINGS.md).

Nel ciclo: refrigerante e aria 20,25–21 °C, tensione ECU 11,522 V, giri e velocità zero. Temperature olio (18,871 °C) e radiatore (20,25 °C) restano campi candidati. STFT circa 0% indica un integratore, non lambda=1; il blocco non fornisce AFR o tensioni O2. Queste letture storiche a motore spento non validano il comportamento in funzionamento; la successiva prova al minimo è descritta sopra. La tensione ECU non è una misura indipendente ai morsetti.

Pressione olio: nessun campo numerico mappato; dettagli nel [decoder](MS42_ANALOG_DECODING.md#campi-non-disponibili). I LED seriali non attestano la validità dei dati ECU: vedere [hardware](APPUNTI_HARDWARE.md#led-della-scheda).

## Riconnessione USB/OTG del monitor

**Prova completata:** l'utente ha scollegato e ricollegato il solo cavo USB/OTG lasciando COM alimentata e presa a 20 poli invariata, poi ha confermato il gesto. Registrazione passiva, senza comandi seriali: rilevati `USB_DISCONNECTED`, stato `disconnected` e dati `disconnected_or_error`, nuova configurazione FTDI 9600 8E1 e ritorno a `idle ready=yes`. Il contatore cumulativo resta `samples=4`, coerente con l'assenza di reset MCU; il budget della nuova connessione riparte da `reads=0`.

Negli otto secondi successivi al ritorno a READY: `rx=0 tx=0`, errori/malformed/dropped zero, nessun nuovo frame o valore numerico storico ripresentato come corrente. [Log completo](../logs/ms42-monitor-hotplug-20261112-225638.txt), [verifiche e tempi osservati](../tests/data/ms42-monitor-hotplug-20261112-225638.json). I dati erano già scaduti prima del gesto; è verificata l'invalidazione dello snapshot e la sua mancata riattivazione alla riconnessione, non una misura della latenza di invalidazione di un campione fresco. È un solo ciclo a riposo, non una prova durante trasferimenti o uno stress test.

Il precedente [tentativo passivo di 240 secondi](../logs/ms42-monitor-hotplug-live-2026-11-12.txt) non aveva rilevato il gesto ed era terminato per attesa scaduta; il relativo [esito incompleto](../tests/data/ms42-monitor-hotplug-live-2026-11-12.json) resta conservato. La nuova cattura supera quella mancanza di evidenza senza modificarla. Al termine registrazione chiusa e COM libera.

## Verifiche software registrate

Ultima esecuzione dopo introduzione LIVE: **16 FTDI, 982 host/mock, 47 DS2, 61 analogici e 1852 controlli monitor**, tutti superati. I controlli includono oltre 300 campioni simulati continui, STOP, errori, riconnessione senza ripartenza, wrap temporale e mantenimento del budget READ/START. [Risultati e hash sorgenti](../logs/ms42-realtime-validation-2026-11-12.json).

Ricompilati con successo main predefinito e monitor; monitor RAM statica 20780 byte, programma 331217 byte. La precedente esecuzione dei 153 controlli core e le build dei cinque ambienti restano nel [rapporto storico](../logs/ms42-monitor-validation-2026-11-12.json); non sono nuove esecuzioni della versione LIVE.

I test simulati non verificano livelli elettrici, tempi fisici o comportamento della centralina. Sulla scheda sono ora provati anche READ, START con tre letture, STOP, scadenza dati e una riconnessione a riposo senza ripartenza. La prova successiva ha verificato anche STOP con transazione pendente e il limite completo di dieci tentativi sul monitor reale. I guasti iniettati restano prove PC; non sono stati provocati sulla vettura.

## Terminale PC compatto

Disponibile [launcher Windows](../Apri-monitor-MS42.cmd) con [istruzioni](GUIDA_UTENTE.md#terminale-compatto-sul-pc): RPM, velocità e acqua; olio non validato. Avvio passivo, LIVE/STOP da tastiera, uscita con conferma STOP. Sette test Python superati, compresa riproduzione della cattura realtime e gestione di dati scaduti/disconnessione; anteprima verificata senza seriale. Interazione live del nuovo terminale ancora da verificare, firmware invariato e nessuna nuova lettura hardware in questa fase.

## Verifiche storiche

| Prova | Evidenza conservata |
|---|---|
| Host avviato ma nessun device, 11 novembre | [Log](../logs/usb-probe-console-2026-11-11.txt), [cronologia USB](PROVA_USB_OTG.md) |
| FTDI pronto dopo power cycle, 12 novembre | [Log](../logs/ftdi-powercycle-2026-11-12.txt) |
| Riconnessione FTDI senza reset | [Log](../logs/ftdi-hotplug-2026-11-12.txt) |
| Sola enumerazione dopo collegamento auto | [Log](../logs/usb-enumeration-car-connected-2026-11-12.txt) |
| Prima lettura MS42 | [Log](../logs/ms42-single-read-2026-11-12.txt), [frame](../tests/data/ms42-analog-2026-11-12.json) |
| Seconda lettura con decoder RPM/refrigerante | [Log](../logs/ms42-decoder-single-read-2026-11-12.txt), [fixture](../tests/data/ms42-analog-decoder-live-2026-11-12.json) |
| Dieci letture e correzione estesa | [Rapporto e artefatti](MS42_EXTENDED_READINGS.md) |

## Ricerca e verifiche ancora aperte

La [ricerca offline su O2, lambda e pressostato](MS42_ANALOG_DECODING.md#ricerca-mirata-dei-campi-mancanti--12-novembre-2026) è documentata con fonti e limiti. Non è stata trovata una mappa completa affidabile per aggiungere richieste: la lista consentita resta il solo blocco analogico. I sensori olio/radiatore sono descritti nella documentazione della famiglia MS42; i nostri campi restano candidati sulla specifica vettura.

L’utente non desidera ora la prova di hotplug durante acquisizione. Restano tecnicamente non verificati perdita ECU e hotplug durante acquisizione/configurazione; restano stabilità prolungata e confronto strumentale di temperature, tensione e flusso aria. STOP con transazione pendente, limite massimo e dieci letture al minimo sono ora verificati. INPA resta rinviato dall'utente; pressostato e pressione olio sono esclusi dal lavoro corrente. Riconfermare le condizioni della vettura prima di nuove sessioni. Priorità nella [roadmap](../ROADMAP.md).
