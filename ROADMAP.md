# Roadmap E46-ESP32

Aggiornata l'11 novembre 2026. Le caselle completate distinguono codice presente e prove storiche; le caselle aperte sono lavoro futuro. Fonti e limiti: [Stato ed evidenze](docs/STATO_E_VERIFICHE.md).

## Base già disponibile

- [x] Nucleo C++17 indipendente da Arduino, decoder PID, parser I-bus, navigazione e suite host sintetica.
- [x] Driver ISO 9141-2 con backend UART/GPIO, ancora non validato sulla vettura.
- [x] Console UART0/QinHeng e profilo ESP32-S3 N16R8 corretti nel codice.
- [x] Build target, test host CTest, upload e console/PSRAM verificati **nella sessione del 10 novembre 2026**, non rieseguiti nel riordino.
- [x] Riordino documentale e archivio degli originali l'11 novembre 2026; nessuna modifica a firmware, configurazioni di build o hardware.

## MVP — prima comunicazione DME tramite FTDI

La [prova separata USB Host](docs/PROVA_USB_OTG.md) è stata compilata e caricata su COM5 l'11 novembre 2026. Lo stack host si avvia, ma **l'enumerazione resta da risolvere**: `devices=0` con chiavetta USB-C. La controprova PC riconosce SanDisk 3.2Gen1, VID/PID 0781:55A9. Occorre identificare la scheda fisica e verificare collegamento/alimentazione della porta e compatibilità della periferica. Il backend FTDI resta da implementare.

1. [ ] Verificare VBUS 5 V, corrente disponibile e topologia D+/D− della porta USB-OTG, con cavo BMW scollegato dalla vettura.
2. [ ] Enumerare il FT232R sull'ESP32-S3; `0403:6001` è l'identificativo riportato nel contesto precedente, da riscontrare sul collegamento host reale.
3. [ ] Implementare il backend USB Host FTDI vendor-specific: descrittori, claim interfaccia, configurazione seriale, endpoint bulk, trattamento dei byte di stato FTDI, errori e disconnessione/riconnessione. Una CDC generica non basta.
4. [ ] Verificare come realizzare slow init, controllo linea ed eco tramite il cavo; il contratto GPIO di `KWire` non diventa automaticamente compatibile con USB. Provare tempi e trasporto sul banco.
5. [ ] Identificare il protocollo realmente utilizzabile dalla MS42 e le linee esposte dal cavo/adattatore. ISO 9141-2 è presente; DS2 e KWP2000 richiederebbero implementazioni distinte.
6. [ ] Ottenere inizialmente **RPM e temperatura refrigerante**, confrontandoli con INPA in sessioni separate. Conservare risposte reali, keyword/header/bitmap se applicabili e condizioni di prova.
7. [ ] Verificare perdita della ECU, spegnimento, riconnessione e dati scaduti prima di ampliare i parametri.

Output iniziale sul PC tramite USB-UART; niente display, GUI o app Android nell'MVP. UART con transceiver resta un'alternativa da decidere separatamente, non il trasporto scelto. Evitare acquisti prima di definire ciò che serve.

## Fasi successive e ricerca

- [ ] Integrare I-bus **in sola ricezione**, dopo l'interfaccia elettrica e le catture reali; la presenza dei tasti e dello stato cruise sul bus va dimostrata.
- [ ] Lasciare CAN fuori dall'MVP; rivalutarlo solo per un'esigenza concreta. Il codice esistente è listen-only, senza mappature BMW.
- [ ] Approfondire DS2 a blocchi e i tempi reali usando le [fonti conservate nel TLDR](quick_read_TLDR.md#tempi-di-lettura-k-line-e-possibilità-ds2). Nessuna frequenza pubblicata da altri progetti è una prestazione già ottenuta qui.
- [ ] Definire alimentazione automotive e comportamento sotto chiave/sleep quando si passerà all'installazione; gli [appunti hardware](docs/APPUNTI_HARDWARE.md) non attestano lavori completati.
- [ ] Valutare diagnostica dettagliata degli errori di avvio/overflow e priorità di polling se le prove ne mostrano la necessità.

## Navigazione dal volante

- [ ] Verificare sulla vettura i messaggi delle frecce e lo stato di abilitazione del cruise.
- [ ] Con cruise disabilitato e stato recente, usare le frecce per cambiare pagina.
- [ ] Con cruise abilitato, impedire il cambio pagina anche quando non sta regolando attivamente la velocità (standby). Uno stato sconosciuto, ambiguo o scaduto deve ugualmente bloccare la navigazione dal volante.
- [ ] Verificare pressioni, rilascio e ripetizioni, senza modificare o sopprimere le funzioni originali dei comandi dell’auto.
- [ ] Se il controllo dal volante funziona correttamente fin dalle prime prove, evitare un pulsante dedicato al cambio pagina. Valutare separatamente un pulsante per sospendere il display principale e le relative richieste; i comandi console UART0/USB-UART restano disponibili per le prove.

La logica conservativa del cruise è già presente nel nucleo, ma le regole specifiche della vettura sono ancora disabilitate: il funzionamento dal volante non è ancora dimostrato.

## Pagine

- [ ] Concordare quali misure visualizzare: l’utente non vuole mostrare tutti i parametri disponibili.
- [ ] Rivedere numero, ordine e raggruppamento delle pagine in base alla selezione.
- [ ] Decidere separatamente se mantenere la lettura dei parametri non visualizzati o ridurre il polling. Il cambio pagina attualmente non modifica l’acquisizione.
- [ ] Valutare un pulsante per attivare/disattivare la visualizzazione sul display principale e sospendere le richieste dei parametri usati esclusivamente dalla pagina. Il semplice spegnimento del display non sospende automaticamente il polling.
- [ ] Mantenere giri e velocità quando l’indicatore di marcia è attivo, condividendo le letture con gli altri utilizzatori senza richieste duplicate. Alla riattivazione della pagina distinguere i valori scaduti da quelli appena ricevuti.
- [ ] Misurare i tempi reali della centralina e valutare la pausa configurabile `pollMs`, attualmente 150 ms. Il minimo di 55 ms accettato dalla validazione del codice non certifica il funzionamento sulla vettura; non ridurre i tempi senza verifica.

## Futuro indicatore LED dei giri — opzionale

Funzione non ancora confermata dall’utente: può essere esclusa dal progetto. Non richiede hardware né polling aggiuntivo finché non viene scelta.

- [ ] Definire un indicatore di circa cinque LED, con proposta iniziale di progressione: uno verde, due gialli e due rossi.
- [ ] Definire se la progressione avviene accendendo LED successivi o cambiandone il colore, e stabilire le soglie RPM configurabili.
- [ ] Prevedere il lampeggio oltre 6000 rpm; definire frequenza, LED coinvolti e isteresi per evitare oscillazioni vicino alla soglia.
- [ ] Definire il comportamento con giri mancanti o scaduti e verificare che la frequenza reale delle letture sia adeguata alla segnalazione.
- [ ] Scegliere hardware, alimentazione e pilotaggio prima di implementare driver o assegnare GPIO.

## Futuro indicatore di marcia

L’utente ha confermato che il cambio è manuale.

- [ ] Prevedere un display dedicato che mostri una singola cifra corrispondente alla marcia stimata.
- [ ] Calcolare la marcia confrontando il rapporto fra giri motore e velocità con i rapporti teorici delle singole marce.
- [ ] Rendere configurabili i rapporti del cambio, il rapporto del differenziale e la circonferenza di rotolamento delle ruote, oppure una calibrazione equivalente verificata.
- [ ] Definire tolleranze e stabilizzazione della stima; verificare anche la freschezza e la distanza temporale tra le letture di velocità e RPM.
- [ ] Gestire arresto, velocità troppo bassa, folle, frizione premuta, cambiata ed eventuale slittamento con un’indicazione di marcia non determinabile. Giri e velocità da soli non identificano sempre la marcia né distinguono con certezza folle e frizione premuta.
- [ ] Identificare i rapporti del cambio manuale e del differenziale effettivamente installati; scegliere display e driver prima dell’implementazione.

Queste voci descrivono requisiti e sviluppi futuri: non aggiungono hardware o funzionalità al firmware attuale.
