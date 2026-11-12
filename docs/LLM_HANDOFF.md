# Handoff

Aggiornato al 12 novembre 2026. [Stato ed evidenze](STATO_E_VERIFICHE.md) è il riferimento per firmware caricato, hash e prove; [guida](GUIDA_UTENTE.md) per i comandi, [roadmap](../ROADMAP.md) per il seguito.

## Stato da cui riprendere

Il monitor `esp32s3-ms42-monitor` aggiornato è caricato su COM5. Nuova modalità `LIVE_MS42` continua a circa 1 Hz fino a STOP, errore o distacco FTDI; READ/START restano limitati a dieci tentativi. Nessun invio al boot/riconnessione, nessuna ripartenza dopo guasto. Contatore a 32 bit saturante, console `reads=N mode=live|bounded`. Il solo distacco PC/chiusura console non invia STOP.

Test software superati e build main/monitor riuscite. Sulla vettura, motore al minimo confermato: un minuto, 60 risposte valide, zero errori; RPM 746–760, refrigerante 58,50–62,25 °C, STFT variabili. CLI, Python e console concordano. [Stato, hash, log e limiti](STATO_E_VERIFICHE.md). Nuovo script `scripts/ms42_live_capture.py --seconds 60` registra ed esegue STOP a fine durata/interruzione gestita.

STOP già accettato, nessun altro TX/frame nei cinque secondi osservati. Ultimo stato `limit ready=yes reads=60 samples=60 data=stale mode=bounded`, `rx=2580 tx=300`, errori zero; COM chiusa. L'utente ha chiesto di fermare tutto e spegnere la macchina; confermato che può farlo. Non presumere che sia ancora accesa: riconfermare le condizioni prima di nuove letture. Nessuna registrazione attiva.

Le prove storiche di STOP pendente, limite e hotplug a riposo restano documentate con il precedente hash. L'utente non desidera la prova di distacco durante acquisizione. INPA ancora rinviato, sensori non calibrati con strumenti esterni; pressostato e pressione olio esclusi.

Nuovo terminale PC `Apri-monitor-MS42.cmd` / `scripts/ms42_dashboard.py`: apertura passiva, L avvia LIVE, S STOP, Q/Ctrl+C STOP con conferma e chiusura. Mostra RPM, velocità, acqua; olio `-- non validata`. Sette test offline e anteprima superati, inclusa riproduzione dei 60 campioni; uso interattivo live non ancora verificato. Nessun upload, apertura COM o richiesta ECU durante questa aggiunta. [Istruzioni](GUIDA_UTENTE.md#terminale-compatto-sul-pc).

## Confini e contratti

Ultima indicazione utente: ignorare pressostato e pressione olio, procedere con robustezza e validazione valori. Prova continua di un minuto completata e arrestata su richiesta dell’utente; non estendere la ricerca ai segnali olio esclusi.


- Main USB opt-in, macro `CAR_ENABLE_USB_MS42=1`; ambiente predefinito `esp32s3` senza USB DS2. Probe separati, ciclo USB condiviso. [Specifica monitor](MS42_MONITOR.md).
- Unico comando ECU consentito `12050B031F`. START è un ciclo esplicito fino al budget residuo di dieci tentativi per connessione; STOP non rinnova il budget. LIVE esplicito prosegue oltre dieci senza azzerare i contatori; non supera blocchi per errore. Nessun avvio automatico, retry, scansione, scrittura o attuazione.
- Store contiene otto metriche con `Source::Ms42`, MAF in g/s e timestamp. Olio/radiatore candidati non pubblicati, carico mg/stroke non associato al carico OBD percentuale. STFT non è lambda/AFR; O2 e pressione olio indisponibili.
- Ricerca parametri conclusa con limiti: manca una definizione diagnostica completa per O2/pressostato. Il file MS420DS0.PRG non è stato trovato nei tre percorsi standard controllati; non è stata eseguita una ricerca di tutto il PC né avviato INPA. [Fonti e seguito offline](MS42_ANALOG_DECODING.md#ricerca-mirata-dei-campi-mancanti--12-novembre-2026).
- Log storici e fixture restano integri, incluse le vecchie righe multibyte errate: usare i risultati corretti collegati nel rapporto. Nessun nuovo cablaggio o acquisto deciso.

## Documentazione

Aggiornare lo stato in luogo; collegare log/fixture e rapporti datati senza aggiungere blocchi di stato a ogni documento. I dettagli nuovi del monitor hanno una specifica dedicata; la ricerca segnali è nel decoder. Il [backup](../archivio/README.md) conserva i testi precedenti. Le istruzioni revocate di AGENTS non vengono ripristinate.
