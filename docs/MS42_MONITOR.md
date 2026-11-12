# Monitor MS42 nel firmware principale

Ambiente esplicito `esp32s3-ms42-monitor`, sorgente `src/main.cpp`, macro `CAR_ENABLE_USB_MS42=1`. Il target predefinito resta `esp32s3`; i tre probe restano disponibili. Comandi nella [guida](GUIDA_UTENTE.md#monitor-ms42-nel-main), prove reali nello [stato](STATO_E_VERIFICHE.md).

## Responsabilità

- [usb_host_runtime.h](../include/usb_host_runtime.h): ciclo USB estratto dal probe, condiviso senza duplicare apertura/configurazione/rilascio. Ogni apertura e rimozione cambia l'identificativo di connessione. Callback e applicazione hanno lo stesso proprietario nel loop.
- [ms42_monitor.h](../include/ms42_monitor.h): controller testabile su PC, parser dei comandi, acquisizione limitata, snapshot e pubblicazione in Store.
- [ms42_monitor_app.h](../include/ms42_monitor_app.h): adattamento Arduino, console e formato delle misure.

La compilazione del monitor rifiuta bus veicolo GPIO abilitati, evitando più trasporti attivi. Il backend [FTDI](FTDI_BACKEND.md), il framing [DS2](MS42_DS2_PROBE.md) e il [decoder](MS42_ANALOG_DECODING.md) conservano contratti separati.

## Acquisizione

Nessuna richiesta al boot o dopo riconnessione. READ acquisisce un campione; START acquisisce fino al budget residuo di dieci tentativi per connessione. LIVE_MS42 avvia invece letture continue fino a STOP, errore o disconnessione, anche quando il budget limitato è esaurito. Il contatore tentativi non viene azzerato: è a 32 bit e satura anziché tornare a zero. Le letture LIVE consumano anche il budget limitato; dopo dieci tentativi READ/START restano rifiutati, mentre un nuovo LIVE esplicito può ripartire se non ci sono errori. Almeno 1000 ms tra invii e 300 ms di RX quieto, una sola transazione in volo. STOP impedisce nuovi invii; una richiesta già accettata dal trasporto viene completata o termina con errore, senza simulare cancellazioni USB. STOP/START non azzera il budget.

La console mostra `mode=live` oppure `mode=bounded` e `reads=N`, senza denominatore fisso. Chiudere il monitor seriale o perdere il collegamento PC non invia STOP: il firmware continua finché riceve STOP oppure rileva un errore/disconnessione FTDI. Lo script [ms42_live_capture.py](../scripts/ms42_live_capture.py) invia STOP a fine durata o interruzione gestita e ne controlla lo stato; la terminazione forzata del processo non può garantirlo.

Comandi completi, mai accodati se rifiutati. Prefissi, suffissi, righe troppo lunghe e caratteri di controllo non attivano acquisizioni. CRLF produce un solo comando. I comandi console vengono elaborati prima di programmare nuovi invii.

Timeout, frame negativo/corrotto, layout errato, errori UART/USB, overflow o perdita host fermano l'acquisizione e invalidano le misure. Blocco fino a nuova connessione fisica/reset, poi resta necessario un nuovo comando. Nessun retry, ricerca di protocolli o altri servizi diagnostici: unico payload `12050B031F`.

## Dati e presentazione

Otto misure pubblicate con timestamp di ricezione e `Source::Ms42`: RPM, velocità, refrigerante, aria, tensione ECU, MAF convertito da kg/h a g/s, STFT delle due bancate. Olio/radiatore candidati non vengono pubblicati come misure confermate; carico mg/stroke non occupa la metrica OBD percentuale. Lambda/AFR, O2 e pressione olio restano indisponibili.

Console compatta a una pagina, aggiornata ogni secondo, con stato di acquisizione e contatori. Dopo 3000 ms senza nuovo campione il dato è scaduto e il valore numerico non viene ripresentato come corrente. Disconnessione/errore invalida subito le misure MS42 senza sovrascriverle con zero o cancellare sorgenti diverse. STOP lascia invecchiare l'ultimo campione.

## Verifiche

[Test dedicati](../tests/ms42_monitor_tests.cpp): boot senza TX, una lettura, ciclo limitato, STOP prima/durante/dopo invio, mancata ripartenza, perdita connessione, errori, layout, timeout, wrap dei contatori/tempo, pubblicazione e scadenza dati. La suite usa un host simulato. La modalità LIVE è verificata oltre 300 campioni (superamento di 10 e 255), ingresso dal limite, STOP in attesa/prima/dopo invio, riavvio esplicito, wrap temporale, errori e riconnessione senza ripartenza. Sono stati inoltre verificati sulla vettura READ, START/STOP, scadenza dati, hotplug a riposo senza ripartenza, STOP con transazione pendente, budget completo di dieci tentativi e dieci campioni al minimo. Condizioni, log e limiti sono riportati nello [stato corrente](STATO_E_VERIFICHE.md); hotplug durante trasferimenti e guasti iniettati non sono verificati sull’hardware.
