# Monitor MS42 nel firmware principale

Ambiente esplicito `esp32s3-ms42-monitor`, sorgente `src/main.cpp`, macro `CAR_ENABLE_USB_MS42=1`. Il target predefinito resta `esp32s3`; i tre probe restano disponibili. Comandi nella [guida](GUIDA_UTENTE.md#monitor-ms42-nel-main), prove reali nello [stato](STATO_E_VERIFICHE.md).

## Responsabilità

- [usb_host_runtime.h](../include/usb_host_runtime.h): ciclo USB estratto dal probe, condiviso senza duplicare apertura/configurazione/rilascio. Ogni apertura e rimozione cambia l'identificativo di connessione. Callback e applicazione hanno lo stesso proprietario nel loop.
- [ms42_commands.h](../include/ms42_commands.h): parser condiviso dei comandi console.
- [ms42_monitor.h](../include/ms42_monitor.h): controller testabile su PC, acquisizione, snapshot e pubblicazione in Store.
- [ms42_monitor_app.h](../include/ms42_monitor_app.h): adattamento Arduino, console e formato delle misure.

La compilazione del monitor rifiuta bus veicolo GPIO abilitati, evitando più trasporti attivi. Il backend [FTDI](FTDI_BACKEND.md), il framing [DS2](MS42_DS2_PROBE.md) e il [decoder](MS42_ANALOG_DECODING.md) conservano contratti separati.

## Acquisizione

Nessuna richiesta al boot o dopo riconnessione. READ acquisisce un campione; START acquisisce fino al budget residuo di dieci tentativi per connessione. LIVE_MS42 avvia invece letture continue fino a STOP, errore o disconnessione, anche quando il budget limitato è esaurito. Il contatore tentativi non viene azzerato: è a 32 bit e satura anziché tornare a zero. Le letture LIVE consumano anche il budget limitato; dopo dieci tentativi READ/START restano rifiutati, mentre un nuovo LIVE esplicito può ripartire se non ci sono errori. Almeno 1000 ms tra invii e 300 ms di RX quieto, una sola transazione in volo. STOP impedisce nuovi invii; una richiesta già accettata dal trasporto viene completata o termina con errore, senza simulare cancellazioni USB. STOP/START non azzera il budget.

La console mostra `mode=live` oppure `mode=bounded` e `reads=N`, senza denominatore fisso. Chiudere il monitor seriale o perdere il collegamento PC non invia STOP: il firmware continua finché riceve STOP oppure rileva un errore/disconnessione FTDI. Lo script [ms42_live_capture.py](../scripts/ms42_live_capture.py) invia STOP a fine durata o interruzione gestita e ne controlla lo stato; la terminazione forzata del processo non può garantirlo.

Comandi completi, mai accodati se rifiutati. Prefissi, suffissi, righe troppo lunghe e caratteri di controllo non attivano acquisizioni. CRLF produce un solo comando. I comandi console vengono elaborati prima di programmare nuovi invii.

Timeout, frame negativo/corrotto, layout errato, errori UART/USB, overflow o perdita host fermano l'acquisizione e invalidano le misure. Blocco fino a nuova connessione fisica/reset, poi resta necessario un nuovo comando. Nessun retry, ricerca di protocolli o altri servizi diagnostici: unico payload `12050B031F`.

## Dati e presentazione

Nel CMD il riepilogo generale resta sempre visibile sopra la pagina selezionata. Un impulso del pulsante GPIO4/GND o `n` cambia soltanto quest'ultima, senza comandi diagnostici. Il firmware emette tutti i 22 valori già decodificati nello snapshot attraverso righe `MS42_DATA` dello stesso campione; il riepilogo include inoltre marcia e LTFT indisponibili. Nessun nuovo polling. Le ulteriori temperature restano candidate, i riscaldatori sono duty-cycle e `fan_raw` è un byte grezzo, non una percentuale validata.

Il monitor integrato trasmette `gear=<0..5>` in ogni riga `MS42_MONITOR state=...`, insieme a campione, età e freschezza. È la stessa stima MCU usata dal digit. La dashboard la riproduce nella testata e nell'eventuale cella marcia; 0 significa sconosciuto (`-` fisico, `--` PC), non folle. Dopo aver rilevato il campo, valori mancanti/errati non attivano un calcolo PC alternativo. Resta il fallback locale per firmware precedenti e demo; il CSV continua a calcolare la propria stima dai frame originali. La sincronizzazione segue la consegna seriale (circa 1 Hz), non è una commutazione elettrica simultanea. Nessuna richiesta ECU aggiuntiva.

Otto misure pubblicate in Store con timestamp di ricezione e `Source::Ms42`: RPM, velocità, refrigerante, aria, tensione ECU, MAF convertito da kg/h a g/s, STFT delle due bancate. Dal 13 novembre la console e la dashboard mostrano anche **temperatura olio non validata**, dal campo già disponibile nello snapshot: `oil_candidate_c = raw × 0,796078431 − 48`, byte 9 dei dati (byte 12 del frame senza eco). Non richiede un nuovo comando ECU.

Il valore olio è esposto come `oil_candidate_c` nella riga `MS42_DATA` e resta qualificato come non validato sul veicolo; non viene inserito nella metrica generica `Metric::Oil` di Store. Il candidato radiatore è ora esposto al PC come `radiator_candidate_c`, con la stessa qualifica non validata; carico mg/stroke non occupa la metrica OBD percentuale. Lambda/AFR, O2 e pressione olio restano indisponibili.

La console trasmette tutte le misure compatte ogni secondo, indipendentemente dalla pagina. Il CMD presenta quattro pagine configurabili; il firmware pubblica `UI_STATE config=<hash> page=<id> index=<1-based> count=<n> gear=<0..5>`. `gear=0` significa non determinabile, non folle. Pulsante e comando `n` avanzano soltanto; `p` è ignorato con avviso. La navigazione non modifica richieste o cadenza DS2. Dopo 3000 ms senza nuovo campione il dato è scaduto e il valore numerico non viene ripresentato come corrente. Disconnessione/errore invalida subito le misure MS42 senza sovrascriverle con zero o cancellare sorgenti diverse. STOP lascia invecchiare l'ultimo campione. [Configurazione, renderer e digit](GUIDA_UTENTE.md#pagine-configurabili-e-pulsante).

La dashboard applica le stesse condizioni di freschezza anche all'olio e rifiuta valori non finiti. Con il vecchio firmware, che non emette `oil_candidate_c`, mostra `--`; per visualizzarlo live serve caricare la nuova build monitor. La build integrata risulta ora caricata; la verifica delle nuove funzioni con dati dell'auto resta da eseguire.

Dal 13 novembre la dashboard espone anche aria, tensione ECU, MAF, STFT e contatori FTDI già presenti nella console, senza nuove richieste. Dashboard e cattura temporizzata condividono [ms42_recording.py](../scripts/ms42_recording.py): console grezza, eventi con timestamp, CSV dei frame validi e riepilogo in `logs/realtime/`. La registrazione è automatica anche all'apertura passiva; LIVE resta esplicito. Il CSV decodifica i campi del frame originale anche con il vecchio firmware. Formato e gestione degli errori nella [guida](GUIDA_UTENTE.md#registrazione-automatica-sul-pc).

## Verifiche

[Test dedicati](../tests/ms42_monitor_tests.cpp): boot senza TX, una lettura, ciclo limitato, STOP prima/durante/dopo invio, mancata ripartenza, perdita connessione, errori, layout, timeout, wrap dei contatori/tempo, pubblicazione e scadenza dati. La suite usa un host simulato. La modalità LIVE è verificata oltre 300 campioni (superamento di 10 e 255), ingresso dal limite, STOP in attesa/prima/dopo invio, riavvio esplicito, wrap temporale, errori e riconnessione senza ripartenza. Sono stati inoltre verificati sulla vettura READ, START/STOP, scadenza dati, hotplug a riposo senza ripartenza, STOP con transazione pendente, budget completo di dieci tentativi e dieci campioni al minimo. Condizioni, log e limiti sono riportati nello [stato corrente](STATO_E_VERIFICHE.md); hotplug durante trasferimenti e guasti iniettati non sono verificati sull’hardware.
