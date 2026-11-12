# Roadmap

Priorità al 12 novembre 2026. Gli esiti sono nello [stato corrente](docs/STATO_E_VERIFICHE.md); qui sono descritti i passi da completare.

## Ultimi tre passi richiesti

1. **Decoder corretto: verifica live completata.** Un campione a quadro acceso e motore spento, 23 campi coincidenti con la CLI, zero errori. Questo verifica la coerenza del decoder, non tutti i sensori.
2. **Monitor PC: integrazione completata.** Ambiente `esp32s3-ms42-monitor`, otto misure, timestamp, scadenza a tre secondi, READ/START/STOP, READ/START limitati a dieci tentativi per connessione, LIVE continuo esplicito e blocco su errore. Test software passati. Stato di upload/avvio e ciò che resta da provare sulla vettura nello [stato corrente](docs/STATO_E_VERIFICHE.md).
3. **Ricerca mirata completata per le fonti disponibili.** [Risultati](docs/MS42_ANALOG_DECODING.md#ricerca-mirata-dei-campi-mancanti--12-novembre-2026): nessuna mappa completa aggiuntiva per O2 sufficientemente documentata; pressostato e pressione olio sono ora esclusi su richiesta dell’utente. Nessuna nuova richiesta aggiunta; serve definizione diagnostica della variante o cattura documentata.

## Prossime verifiche

L’utente ha scelto prove realtime continue e non desidera ora la prova di disconnessione USB durante acquisizione. LIVE_MS42 mantiene la frequenza di un secondo, STOP e arresto sugli errori; nessun aumento della frequenza o nuovo servizio ECU.

- READ singolo, START con tre letture, STOP, scadenza dati e una riconnessione fisica a riposo senza ripartenza: collaudati sul veicolo. Verificati anche STOP durante risposta e limite massimo di dieci tentativi; resta riconnessione durante trasferimenti. Evidenze nello stato corrente.
- Stabilità prolungata, perdita ECU e hotplug durante configurazione/trasferimenti. Dieci letture al minimo completate, giri circa 1000 confermati dal contagiri; confronto INPA ancora rinviato dall'utente. Validazione strumentale degli altri sensori da completare.
- Analizzare offline un `MS420DS0.PRG` della propria installazione o una fonte equivalente per eventuali nuovi servizi. Nessuna scansione di comandi o modifica ECU. Confermare olio/radiatore e le altre misure con un riferimento indipendente.

## Decisioni mantenute

Pressostato e pressione olio esclusi dal lavoro corrente su richiesta dell’utente. Le note di ricerca già raccolte restano storiche; non proseguire la ricerca né aggiungere questi segnali.


- Percorso scelto: cavo BMW FT232R su USB Host, output iniziale PC. ISO 9141 UART è distinto; non serve adattare lo slow init per usare il comando DS2 già verificato.
- I-bus solo in ricezione, dopo interfaccia elettrica e catture reali. CAN fuori dall'MVP; codice esistente listen-only, mappatura BMW assente.
- Alimentazione automotive, sottochiave e sleep da definire per l'installazione. Gli [appunti hardware](docs/APPUNTI_HARDWARE.md) non sono uno schema validato. Nessun acquisto prima di una necessità definita.

## Pagine e comandi

Selezionare misure, numero e ordine delle pagine con l'utente. Nel nucleo predefinito cambio pagina e spegnimento display non sospendono le richieste; il monitor MS42 dispone di STOP indipendente dalla pagina. Valutare una pausa per i dati usati solo dalla pagina; giri e velocità, se servono alla marcia stimata, devono essere condivisi senza duplicare richieste. Al ritorno distinguere campioni scaduti e nuovi.

Navigazione dal volante solo con cruise **esplicitamente disabilitato e recente**. Cruise abilitato anche in standby, sconosciuto, ambiguo o scaduto blocca il cambio pagina. Il filtro esiste nel nucleo; messaggi reali dei tasti/cruise ancora da identificare. Gestire pressione, rilascio e ripetizioni senza modificare o sopprimere funzioni originali dell'auto. Se il volante funziona, evitare un pulsante dedicato al cambio pagina; un pulsante pausa è una decisione diversa.

## Marcia e LED futuri

Cambio manuale: stimare la marcia dal rapporto RPM/velocità richiede rapporti effettivi di cambio/differenziale e ruote, oppure calibrazione equivalente. Usare campioni freschi e temporalmente coerenti, tolleranze e stabilizzazione. Arresto, velocità minima, folle, frizione premuta, cambiata o slittamento devono poter produrre “non determinabile”; giri e velocità non distinguono sempre queste condizioni. Display a cifra singola e driver da scegliere in seguito.

LED giri opzionali, non ancora confermati: proposta di circa cinque LED (verde, due gialli, due rossi), soglie configurabili e lampeggio oltre 6000 rpm con isteresi. Definire progressione, comportamento con dati scaduti, frequenza reale disponibile, alimentazione e pilotaggio. Nessun hardware o polling aggiuntivo finché la funzione non viene scelta.
