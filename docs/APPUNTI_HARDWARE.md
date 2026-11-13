# Hardware e dati della vettura

Informazioni trascritte dai precedenti input.md ed E46-ESP32_CODEX_CONTEXT.md. **Non sono uno schema di cablaggio verificato.** Identità e percorso nello [stato corrente](STATO_E_VERIFICHE.md#identità-e-percorso-scelto).

Il 12 novembre l'utente ha riferito la chiusura del ponte USB-OTG; le prove successive hanno ottenuto enumerazione FTDI e comunicazione MS42. Le foto, le misure e la sospensione dell'intervento descritte sotto sono osservazioni precedenti dell'11 novembre. Non attestano tensioni sotto carico o revisione PCB definitiva.

## Ruote e rapporti della vettura

Vettura di riferimento confermata dall'utente: **320i E46 berlina prerestyling del 2000, 2.0 M52TUB20, 150 CV, MS42, Getrag S5D 250G**. Le schede della successiva 320i 2.2 M54 da 170 CV non identificano questo esemplare.

Fonte: [foto ruote e rapporti](../Photo/e46-rapporti-cambio-differenziale-ruote-16-17.jpg), trascritta il 13 novembre 2026. **Riferimento corrente scelto dall'utente: 225/45 R17**. Conservare anche la configurazione da 16″ per un eventuale cambio futuro.

| Parametro | 17″ — riferimento corrente | 16″ — alternativa conservata |
|---|---:|---:|
| Pneumatico | 225/45 R17 | 205/55 R16 |
| Larghezza | 225 mm | 205 mm |
| Spalla / larghezza | 45% | 55% |
| Diametro cerchio | 17 pollici | 16 pollici |
| Diametro totale nominale | 634,3 mm | 631,9 mm |
| Circonferenza riportata nella foto | 1993 mm | 1985 mm |

La riga «Raggio» della foto indica la misura del cerchio in pollici, cioè il diametro, non il raggio geometrico. Diametro nominale = diametro cerchio × 25,4 + 2 × larghezza × spalla / 100. Le circonferenze sono quelle arrotondate riportate nella foto; non sono misure del rotolamento sotto carico.

| Trasmissione | Rapporto riportato |
|---|---:|
| Differenziale | 3,45:1 |
| 1ª marcia | 4,2:1 |
| 2ª marcia | 2,5:1 |
| 3ª marcia | 1,7:1 |
| 4ª marcia | 1,2:1 |
| 5ª marcia | 1,0:1 |

Regime massimo usato nel foglio: **6500 rpm**, dato di calcolo della foto, non soglia operativa verificata. Retromarcia non indicata. I rapporti sono conservati con la precisione visibile; non sono stati verificati sul cambio/differenziale montato.

La tabella sopra conserva la trascrizione originale della foto. Dopo la conferma del cambio da parte dell'utente, il calcolo usa i seguenti **rapporti nominali del Getrag S5D 250G**, al posto di quelli arrotondati:

| Marcia | Rapporto nominale |
|---|---:|
| 1ª | 4,23:1 |
| 2ª | 2,52:1 |
| 3ª | 1,66:1 |
| 4ª | 1,22:1 |
| 5ª | 1,00:1 |
| R | 4,04:1, solo riferimento; non rilevabile dal rapporto da solo |

Fonte per la tabella completa: [manuale d'officina Bentley E46, sezione 230-1, tabella «Manual transmission gear ratios», colonna Getrag S5D 250G (copia)](https://www.technirevue.com/revue_technique/revue-technique-serie3-e46.pdf). La [scheda tecnica BRSCC Compact 2025, pagina 28](https://brscc.co.uk/wp-content/uploads/2025/01/BMW-Compact-Class-Tech-File-2025.pdf) conferma i cinque rapporti avanti e documenta che questa famiglia di cambi è stata condivisa da 316, 318, Z3 e alcune sei cilindri, con rapporti invariati fra le varianti elencate. La condivisione riguarda il cambio: non implica motori, campane, differenziali e intera meccanica identici. Manteniamo il differenziale 3,45 della foto della vettura.

L'indicatore PC usa **diametro 634,3 mm**, circonferenza calcolata `π × diametro` = **1992,712 mm** (1993 mm arrotondati nella foto), differenziale **3,45** e rapporti nominali sopra. La stima teorica è `velocità_kmh = rpm × 60 × circonferenza_mm / (rapporto_marcia × rapporto_differenziale × 1 000 000)`. Entrambi i diametri sono conservati in `scripts/ms42_gear.py`; il predefinito è quello da 17″. I parametri sono documentali e l'identificazione del cambio è riferita dall'utente: la stima non è ancora calibrata su strada. [Indicatore e limiti](GUIDA_UTENTE.md#indicatore-della-marcia-stimata).

### Retromarcia e display a una cifra

Ricerca corretta il 13 novembre 2026: **R = 4,04:1 è il rapporto nominale documentato del Getrag S5D 250G**, ora identificato dall'utente come il cambio della vettura. Fonte: tabella specifica del cambio citata sopra. Ritirato il precedente riferimento alla 320i Touring 2003 da 170 CV, non adeguato a identificare la nostra auto. `REVERSE_RATIO_REFERENCE` conserva il rapporto e lo riporta nei metadati delle nuove sessioni; non lo aggiunge alle marce riconoscibili senza un segnale di direzione/retro.

Il nostro decoder usa velocità `uint8_t`, senza segno, e non mappa un bit di retro. Confronto teorico: 4,04 differisce di circa 4,5% dalla prima 4,23, dentro la tolleranza del 6%. A 2000 rpm si avrebbero circa 17,16 km/h in retro contro 16,39 in prima: velocità intera e slittamento impediscono una distinzione affidabile. L'attuale stima può quindi indicare 1 anche andando indietro; non basta conoscere il rapporto R.

Il [BMW TIS per E46 320Ci M52TU, revisione alberi S5D 200G/250G](https://workshop-manuals.com/bmw/3_series_e46/320ci_m52tu_coupe/2_repair_instructions/23__manual_transmission_%28mech%29/21__transmission_shafts/3_ra__complete_removal_and_installation_of_input_and_output_shafts_%28s5d_200g__250g%29/page_1041/) documenta un interruttore retromarcia sul cambio. Questo offre una strada per rilevare **retro inserita**, anche a veicolo fermo; non dimostra che l'auto stia effettivamente arretrando. La sua acquisizione richiede schema specifico e ingresso automotive adattato/protetto, da progettare; nessun collegamento GPIO è stato implementato. Un eventuale messaggio I/K-bus in ascolto passivo è un'alternativa da identificare e verificare, non un segnale già disponibile su USB/DS2.

Obiettivo richiesto: display a un carattere con `1–5`, `R` quando un segnale indipendente valido conferma la retro, `-` se il dato è sconosciuto/scaduto. Su sette segmenti si può usare una `r` stilizzata; per una R maiuscola leggibile valutare quattordici segmenti o un piccolo display grafico. Non mostrare N deducendola da velocità zero. Con un futuro segnale retro valido: attivo dà R anche da fermi, inattivo consente la stima avanti, sconosciuto non deve essere interpretato come inattivo. Hardware e priorità del segnale restano da implementare; nessuna prova sull'auto eseguita.

**Decisione corrente dell'utente:** applicare i cinque rapporti nominali avanti; rinviare l'implementazione della retro. La costante 4,04 è solo documentale/metadato e non partecipa alla selezione delle marce.

### Retro dal connettore radio o dal collegamento diagnostico

Ricerca del 13 novembre 2026, senza collegamenti o richieste alla vettura:

| Percorso | Evidenza | Disponibilità nel progetto |
|---|---|---|
| Radio, K-bus | Il BMW WDS assegna il K-bus al pin 7 del connettore radio X18126 a 17 poli. In quel pinout non compare un ingresso/uscita dedicato alla retro | Possibile punto di ascolto con interfaccia appropriata; il connettore effettivo della vettura/adattatore resta da identificare |
| Messaggio retro sul bus | I-BUS App usa il segnale quando presente, ma gli autori precisano che alcune E46 non lo trasmettono | Nessuna cattura della nostra auto: assenza di messaggio non equivale a retro disinserita. Un ascolto passivo non richiederebbe nuove interrogazioni MS42 |
| FTDI/K-line verso MS42 | Il pinout MS42 pubblicato da MS4X documenta ingresso luci retro X60002/2 e uscita verso quadro X60004/19 | La DME ha un percorso elettrico per questo stato. Leggerlo via DS2 è una possibilità da indagare, non una funzione diagnostica già identificata |
| Dati MS42 già raccolti | Nel decoder e nella definizione ADX usata non è mappato alcuno stato retro; velocità senza segno | Non ricavabile in modo affidabile dalle misure correnti. Non assegnare significati ai byte non decodificati per tentativi |

Fonti: [BMW WDS, radio N9/X18126](https://wds.psjr.org/en/e46/zinfo/E46_PN9F.htm), [FAQ degli autori I-BUS App, limite segnale retro su alcune E46](https://wiki.ibus-app.de/index.php?title=FAQ), [MS4X, pinout Siemens MS42](https://www.ms4x.net/index.php?title=Siemens_MS42_Pinout), [definizione ADX standard usata dal decoder](https://github.com/ChrisHolmgaard/ALDLdroid/blob/main/BMW%20MS42%20-%20standard.adx). Il [codice degli autori BlueBus](https://github.com/tedsalmon/BlueBus/blob/master/firmware/application/lib/ibus.c) decodifica la posizione cambio dai messaggi IKE: è un riferimento per la ricerca, non prova di presenza sulla nostra E46 manuale.

Il **terminale R al pin 5 della radio significa alimentazione accessori/posizione radio della chiave, non retromarcia**. I/K-bus abitacolo e K-line diagnostica sono reti distinte: il cavo FTDI attuale non diventa un ricevitore del bus radio per sola modifica software. Nessun bus a livello veicolo va collegato direttamente a un GPIO ESP32.

Per riutilizzare il collegamento già montato, il prossimo lavoro possibile è cercare offline la definizione di un servizio di sola lettura degli stati digitali MS42, con byte/bit e validità documentati. Se richiede un blocco diverso, aggiunge una transazione: non promettere costo nullo sul polling. Non sono stati trovati in questa ricerca comando, offset e bit sufficienti per implementarlo. Eventuale accesso al quadro tramite diagnostica dipende anche dalle linee esposte dal cavo/adattatore a 20 poli e va verificato separatamente. INPA e nuove prove hardware restano rinviati; nessun nuovo comando consentito è stato aggiunto.

## Pulsante e digit 5161BS

Scelta utente del 13 novembre: rinviato il K/I-bus del volante, usare un pulsante locale e un display a sette segmenti **5161BS** a dieci pin. Il pulsante, escluso durante la demo digit, è stato **riabilitato su GPIO4/GND** per cambiare la pagina nel CMD. Digit cablato dall'utente secondo la tabella sotto, sette resistenze da 330 ohm e comuni a 3,3 V confermati. Demo 0–9 e trattino completata su COM5; **l'utente conferma visivamente tutte le cifre corrette, senza segmenti mancanti**. Questo verifica il test sintetico del digit, non la stima marcia su strada. Il bus della radio resta scollegato dall'ESP32.

**Pulsante Arduino a quattro piedini:** GPIO4 a un contatto, GND all'altro contatto, scelti fra coppie diverse. Ogni coppia è già unita internamente: verificare a scheda spenta che i due piedini scelti conducano solo premendo. Ingresso `INPUT_PULLUP`, nessuna resistenza esterna necessaria per la prova con cavetti corti. Antirimbalzo 35 ms e una sola azione per pressione; nessuna azione lunga o navigazione indietro.

**5161BS ad anodo comune:** pin comuni **3 e 8 al 3V3 dell'ESP32**, punto decimale pin 5 non collegato. Ogni segmento deve avere **la propria resistenza da 330 ohm**, sette in tutto. Non usare una sola resistenza sui comuni e non alimentare i comuni a 5 V nel pilotaggio diretto GPIO. A circa 2,1 V di caduta LED, 330 ohm limita la corrente a circa 3,6 mA per segmento; luminosità da riscontrare sul componente reale.

| Segmento | Pin del 5161BS | Collegamento configurato |
|---|---:|---|
| a, orizzontale superiore | 7 | GPIO13 tramite 330 ohm |
| b, verticale alto destra | 6 | GPIO14 tramite 330 ohm |
| c, verticale basso destra | 4 | GPIO10 tramite 330 ohm |
| d, orizzontale inferiore | 2 | GPIO9 tramite 330 ohm |
| e, verticale basso sinistra | 1 | GPIO3 tramite 330 ohm; spostato dall'utente da GPIO46 |
| f, verticale alto sinistra | 9 | GPIO12 tramite 330 ohm |
| g, centrale | 10 | GPIO11 tramite 330 ohm |
| Anodi comuni | 3, 8 | 3V3 |
| Punto decimale | 5 | Non collegato |

Numerazione vista **dal davanti**, cifra diritta e punto in basso a destra: fila superiore da sinistra `10 9 8 7 6`, inferiore `1 2 3 4 5`. I numeri del display sono distinti dai numeri GPIO: per esempio pin 4 del display va al GPIO10 tramite resistenza. GPIO4 è dedicato al pulsante verso GND, senza filo al positivo 3,3 V.

Fonte del pinout e delle caratteristiche: [datasheet del produttore TOPLITE TOP-CA-5161BS, pagina 2/6 per il circuito](https://www.ledtoplite.com/uploadfile/2014/0808/20140808114932726.pdf). Sigla riferita dall'utente, produttore del suo esemplare non ancora confermato; prima di alimentare verificare polarità e piedinatura dell'esemplare con modalità prova-diodi o una prova a 3,3 V attraverso 330 ohm. Effettuare il cablaggio a scheda non alimentata.

Profilo aggiornato in [config/display.json](../config/display.json): `button.gpio=4`, digit abilitato, `common=anode`, segmenti a..g sui GPIO **13, 14, 10, 9, 3, 12, 11**. Il codice accende i segmenti portandoli LOW, inizializza le uscite spente e nel monitor mostra `-` finché la marcia non è determinabile. Non occorre un decoder esterno per questa prova a bassa corrente. [Uso, configurazione e limiti](GUIDA_UTENTE.md#pagine-configurabili-e-pulsante).

**GPIO46 non è più collegato al segmento e.** È un pin di strapping relativo al boot; è rimasto escluso dal validatore. GPIO3 è anch'esso di strapping, ma riguarda la sorgente JTAG: il [datasheet Espressif, sezione 3.4 e tabella 3-5](https://documentation.espressif.com/esp32-s3_datasheet_en.pdf) lo indica ignorato con `STRAP_JTAG_SEL=0`. Il 13 novembre, su questa scheda, lettura non distruttiva con esptool del registro `0x60007038` = `0x00000000`: bit 24 `STRAP_JTAG_SEL=0`, bit 22 `DIS_USB_JTAG=0`. Indirizzo e bit riscontrati negli header del SDK ESP32-S3 installato; **nessun eFuse modificato**. L'eccezione del validatore è limitata al segmento e su GPIO3, non autorizza altri usi di pin riservati.

La simulazione offline usa le stesse maschere del driver: [cifre, disegno e livelli GPIO](evidenze/5161bs-simulazione-2026-11-13.txt). La prova fisica usa il target isolato `esp32s3-digit-demo`, cambia simbolo ogni 1500 ms e non include USB Host, FTDI, protocolli auto o pulsante. [Cattura COM5](evidenze/5161bs-demo-2026-11-13.txt) e [verifica](evidenze/5161bs-demo-2026-11-13.json). Dopo questa prova il monitor MS42 con digit integrato ha sostituito la demo. La marcia MCU viene inviata anche al CMD; pulsante sempre escluso. Caricamento e prova a riposo nello [stato corrente](STATO_E_VERIFICHE.md#firmware-effettivamente-caricato).

## Cavo diagnostico e scheda

### Foto della scheda e identificazione provvisoria

Nelle nuove foto dell'11 novembre 2026, [fronte](../Photo/esp32-s3-n16r8-fronte-2026-11-11.jpg) e [retro](../Photo/esp32-s3-n16r8-retro-ponte-usb-otg-2026-11-11.jpg), si riconoscono il modulo ESP32-S3-WROOM-1 N16R8, RST/BOOT, la piazzola frontale `IN-OUT` e le porte posteriori etichettate `COM` e `USB`. Sul retro, sopra la porta `USB`, sono visibili due piazzole contrapposte accanto alla scritta `USB-OTG`: **apparivano separate, senza ponte di stagno nelle foto dell'11 novembre**. Si tratta di osservazione fotografica, non di misura di continuita. Layout e bridge CH343 sono compatibili con la famiglia **YD-ESP32-S3**; produttore effettivo e revisione PCB rimangono da confermare.

Il [repository del produttore VCC-GND](https://github.com/vcc-gnd/YD-ESP32-S3) descrive due USB-C e bridge CH343P. Lo schema di riferimento YD V1.4, [nel repository](https://github.com/vcc-gnd/YD-ESP32-S3/blob/main/5-public-YD-ESP32-S3-Hardware%20info/YD-ESP32-S3-SCH-V1.4.pdf) e [nella copia PDF consultabile](https://mischianti.org/wp-content/uploads/2023/08/YD-ESP32-S3-SCH-V1.4.pdf), distingue le piazzole `USB-OTG` e `IN-OUT`: non sono nomi intercambiabili. Questa corrispondenza è una pista per verificare l'alimentazione della porta, non autorizza a trasferire alla scheda fotografata collegamenti non riscontrati.

È disponibile anche lo [schema locale YD-ESP32-S3 V1.4](../Photo/yd-esp32-s3-schema-elettrico-v1.4.png), identificato dal cartiglio dell'immagine. Mostra distintamente `USB-OTG` e `IN-OUT`; resta un riferimento di famiglia, non la verifica della revisione della scheda fotografata. Tutte le dieci immagini del progetto sono raccolte in `Photo/`: foto dell'esemplare, schema di riferimento, tabella rapporti e sei immagini commerciali con prefisso `venditore-`.

### Misure del ponticello riferite dall'utente

L'11 novembre 2026 l'utente ha eseguito con un multimetro i controlli guidati: a scheda scollegata non rileva continuità fra le due piazzole `USB-OTG`. Le tensioni seguenti sono riferite a GND, con una sola porta alimentata dal PC per volta e senza periferica:

| Alimentazione dal PC | Piazzola lontana dalle porte | Piazzola vicina alle porte |
|---|---:|---:|
| Solo COM | 4,6 V | circa 1 V |
| Solo USB/OTG | 4,6 V | 5 V |

Sono misure riportate dall'utente, non acquisite dall'agente. Sono coerenti con la piazzola vicina collegata al VBUS della porta USB e quella lontana alla linea di alimentazione della scheda dopo un diodo; quest'ultima attribuzione resta un'inferenza dal comportamento elettrico e dallo schema di famiglia. Alimentando da COM, la porta OTG non riceve la normale tensione di alimentazione USB: la sola configurazione software Host non risolve questo punto.

La precedente indicazione di saldare era troppo definitiva rispetto all'identificazione ancora incompleta della revisione. L'utente ha chiesto conferme documentali prima di intervenire: **all'11 novembre la saldatura era sospesa e non risultava eseguita**; il successivo intervento riferito dall'utente è registrato sopra. Non modificare `IN-OUT` sulla base di queste osservazioni.

Fonti consultate per chiarire il motivo del ponte:

- [Resoconto originale di maxgerhardt, PlatformIO, 4 ottobre 2025](https://community.platformio.org/t/esp32-s3-as-usb-host-with-tinyusb/52691/2): l'autore riferisce una prova su ESP32-S3-DevKitC-N16R8 con tastiera USB. Spiega che `USB-OTG` bypassa un diodo, permettendo alla linea alimentata da COM di fornire energia alla porta USB. Include schema e foto dell'intervento e avverte del rischio di retroalimentazione con entrambe le porte collegate a sorgenti. Nel suo montaggio ha chiuso anche `IN-OUT`: non trasferire automaticamente quella modifica al nostro esemplare.
- [Repository della prova dello stesso autore](https://github.com/maxgerhardt/esp32s3-usb-host-keyboard): il README specifica che il ponte `USB-OTG` alimenta USB da COM e riporta la prova con adattatore USB-C/USB-A e tastiera. Conferma del medesimo esperimento, non una verifica indipendente o una prova della nostra chiavetta USB-C diretta.
- [Schema originale VCC-GND V1.4](https://github.com/vcc-gnd/YD-ESP32-S3/blob/main/5-public-YD-ESP32-S3-Hardware%20info/YD-ESP32-S3-SCH-V1.4.pdf): riferimento del produttore per questa famiglia; la corrispondenza esatta con la revisione dell'esemplare fotografato non è certificata.

Le fonti e le misure sostengono la spiegazione del ponte di alimentazione, ma non garantiscono che qualsiasi clone abbia lo stesso circuito. Per decidere l'intervento sul nostro esemplare occorre riscontro del modello/revisione tramite documentazione del venditore o tracciamento del circuito. Non collegare due sorgenti di alimentazione dopo un eventuale ponte. Nella fase precedente al ponte restavano da verificare tensione sotto carico, ruolo USB-C/CC ed enumerazione: il ponte non configura il software Host e non certifica il funzionamento dati.


### Immagini della descrizione commerciale

Esaminati i sei file caricati in `Photo/` l'11 novembre 2026:

- [Layout e funzione delle porte](../Photo/venditore-esp32-s3-dimensioni-porte.png) e [pinout fotografico](../Photo/venditore-esp32-s3-pinout.png): disposizione compatibile con la scheda fotografata dall'utente, con `IN-OUT`, RGB, due USB-C e modulo S3. Confermano la distinzione dichiarata fra porta nativa USB/OTG e bridge seriale, ma non identificano produttore/revisione del PCB.
- [Schema separato](../Photo/venditore-esp32-s3-schema-elettrico.jpg) e [schema nella descrizione](../Photo/venditore-esp32-s3-schema-periferiche.png): medesimo disegno a bassa risoluzione; non consente di ricostruire con affidabilità il collegamento del ponticello `USB-OTG` presente sul retro dell'esemplare. Non viene trattato come conferma della saldatura.
- [Specifiche generali](../Photo/venditore-esp32-specifiche-wifi-bluetooth.png) e [istruzioni di programmazione](../Photo/venditore-esp32-c3-programmazione.png): la descrizione contiene anche riferimenti a ESP32-C3, non al modulo S3 fisicamente osservato; è materiale commerciale misto, non prova di una revisione diversa o di una scheda C3.

Nessuno dei sei file documenta il circuito interno del cavo BMW o la sua alimentazione USB. La presenza di diodi e il comportamento misurato sostengono l'ipotesi di alimentazione separata, ma a quella data la modifica era sospesa su richiesta dell'utente. Per risolvere il dubbio occorre la conferma del venditore sullo specifico PCB oppure uno schema leggibile che includa il ponticello; non sono state eseguite nuove misure, saldature o prove USB.

### Informazioni precedenti sul cavo

Il precedente contesto riporta che il cavo BMW USB-K+DCAN con FT232R funziona con INPA; rimane da verificare quali linee del connettore BMW siano esposte contemporaneamente dal cavo e dall'adattatore. Su Linux era normalmente `/dev/ttyUSB0`, distinto dalla `/dev/ttyACM0` QinHeng della scheda. Nessuno di questi nomi porta è fisso su altri PC.

La scheda è descritta come ESP32-S3 QFN56 revisione v0.2, 240 MHz dual core, quarzo 40 MHz, flash 16 MB e PSRAM embedded 8 MB (`AP_3v3` nel resoconto esptool). Il layout completo dei GPIO e l'alimentazione VBUS della porta OTG non sono stati verificati.

## Pinout riportati negli appunti originali

I numeri seguenti sono contatti di connettori veicolo, **non GPIO ESP32**. Manca una verifica sullo schema specifico della vettura e dell'adattatore radio; non usarli come istruzioni di collegamento. Non è stato deciso alcun retrofit del pin 8 OBD.

| Connettore | Pin | Significato riportato nello storico |
|---|---|---|
| BMW circolare 20 poli | 14 | +12 V batteria / KL30 |
| BMW circolare 20 poli | 15 | RXD / linea wake-up dei sistemi precedenti |
| BMW circolare 20 poli | 17 | TXD II / K-line motore |
| BMW circolare 20 poli | 19 | Massa |
| BMW circolare 20 poli | 20 | TXD / D-Bus diagnostico BMW |
| OBD abitacolo | 4, 5 | Massa |
| OBD abitacolo | 7 | TXD II / K-line |
| OBD abitacolo | 8 | TXD / D-Bus; descritto come non popolato sulla vettura |
| OBD abitacolo | 16 | +12 V |
| Radio, connettore non identificato con certezza | 5 | ACC |
| Radio, connettore non identificato con certezza | 7 | K-bus / I-bus |
| Radio, connettore non identificato con certezza | 9 | +12 V |
| Radio, connettore non identificato con certezza | 15 | Massa |
| Radio, connettore non identificato con certezza | 19 | Vecchio appunto luci non applicabile al connettore X18126 a 17 poli; non usare |

Gli appunti descrivono una coppia intrecciata giallo/marrone e giallo/nero come possibile CAN, senza assegnare con certezza H/L. CAN non risulta cablato nel progetto ed è fuori dall'MVP. L'affermazione generica iniziale che si possano inviare comandi CAN non descrive il firmware, che è listen-only.

Riscontro documentale successivo: **se** la radio monta X18126 a 17 poli, il WDS indica illuminazione al pin 13, K-bus al 7, terminale R accessori al 5, KL30 al 9 e massa al 15. Questa corrispondenza non identifica da sola il connettore/adattatore presente; dettagli e fonte nella [ricerca retro](#retro-dal-connettore-radio-o-dal-collegamento-diagnostico).

K-line diagnostica e I/K-bus abitacolo sono distinti. I-bus usa nel codice 9600 8E1, ma il significato BMW dei messaggi e la presenza dei tasti/cruise sono da riscontrare. Servono interfacce elettriche compatibili: 12 V, K-line e I-bus non vanno collegati direttamente ai GPIO a 3,3 V. Il percorso MVP usa il cavo BMW esistente; un transceiver UART sarebbe una scelta separata.

## Lavori e materiali menzionati in input.md

| Appunto precedente | Stato da mantenere |
|---|---|
| Scatola di distribuzione, morsetti BAT/GND già ponticellati e ACC da completare | Resoconto iniziale non ricontrollato; stato attuale sconosciuto |
| Contenitore LEGO Technic, isolamento e fissaggio morsetti, continuità e assenza corti | Idea storica di costruzione, non contenitore o impianto validato |
| Collegamento al cablaggio adattatore radio tramite connettore rapido | Proposta di installazione da verificare |
| Spostare alimentazione dashcam su BAT/ACC/GND | Lavoro collaterale proposto, non completamento accertato né parte dell'MVP firmware |
| Convertitore automotive 12→5 V con protezioni; ACC se non serve alimentazione a vettura spenta | Requisito d'installazione da definire; non esiste sleep automatico nel codice |
| Arduino Uno e LCD 16×2 descritti come già disponibili | Inventario storico da riconfermare; nessun driver LCD nel progetto |
| OLED, sensori temperatura/pressione olio, manometri, buzzer | Idee successive senza scelta hardware o implementazione |

La scelta/acquisto della scheda ESP32-S3 è superata dall'identificazione della N16R8. Il vecchio obiettivo “primo risultato sul display LCD” è stato sostituito dall'MVP con output PC. Display, marcia e LED sono gestiti nella [roadmap](STATO_E_VERIFICHE.md#prossimi-passi); i LED restano esplicitamente opzionali.

## LED della scheda

I piccoli LED TX/RX sono indicatori di attività seriale verso il PC: verde TX e blu RX è l'identificazione probabile riferita alla famiglia della scheda, non una mappa del PCB confermata. Non significano “ECU corretta” o “errore motore”. Il LED RGB quadrato non è pilotato dal probe attuale.

Il [repository YD-ESP32-S3](https://github.com/vcc-gnd/YD-ESP32-S3) indica UART TX GPIO43, RX GPIO44 e RGB GPIO48 per quella famiglia. Produttore e revisione dell'esemplare restano da confermare; non assegnare nuovi GPIO sulla sola base del colore osservato.


## Cronologia USB Host

Cronologia delle prove dell'11–12 novembre 2026. Per il firmware caricato e le verifiche correnti usare [stato ed evidenze](STATO_E_VERIFICHE.md); per riprodurre le modalità usare la [guida](GUIDA_UTENTE.md). Non è una procedura di cablaggio.

| Fase | Risultato e fonte |
|---|---|
| 11 novembre: primo probe su COM5 | Build/upload e stack host avviati; nessuna periferica enumerata |
| Controprova SanDisk su PC | Periferica riconosciuta sul PC; non prova del percorso OTG ESP32 |
| 12 novembre: dopo ponte USB-OTG | Utente riferisce enumerazione/riconnessione SanDisk e FTDI `0403:6001`; identificazione e misure precedenti negli [appunti hardware](APPUNTI_HARDWARE.md) |
| Primo firmware FTDI | Upload riuscito; inizialmente `devices=0` anche dopo riconnessione |
| Power cycle e hotplug FTDI | FTDI pronto, stati bulk senza errori; [un hotplug](../logs/reference/ftdi-hotplug-2026-11-12.txt) con `connects=2 disconnects=1`, senza reset MCU |
| Sola enumerazione e ripristino | Inizialmente nessun device; FTDI enumerato dopo power cycle sul banco e stabile dopo collegamento dichiarato alla 20 poli, quadro spento. Vendor FTDI e bulk disabilitati |
| Payload reali successivi | Letture MS42 con quadro acceso e motore spento: [prima transazione](MS42_DS2_PROBE.md#prima-lettura-reale-riuscita---12-novembre-2026), [dieci campioni](MS42_ANALOG_DECODING.md#dieci-letture-estese--12-novembre-2026) |

I log preliminari di upload, attese senza device e controprove sono stati rimossi nella pulizia del 13 novembre; questa cronologia ne conserva il riepilogo. Il power cycle ha ripristinato l'enumerazione, ma la causa dei precedenti `devices=0` non è dimostrata. La cattura hotplug conservata contiene lo stato dopo il gesto, non tutti i messaggi durante il distacco; prova un ciclo, non uno stress test.

Le prime prove FTDI verificavano solo configurazione e stati, senza loopback disponibile. Le transazioni DS2 successive dimostrano payload reali IN/OUT, ma non misurano indipendentemente il baud né certificano alimentazione, revisione PCB o comportamento di ogni guasto. Non ponticellare pin del cavo BMW per ricavare un loopback.
