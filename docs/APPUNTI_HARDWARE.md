# Appunti hardware da verificare

Informazioni trascritte dai precedenti input.md ed E46-ESP32_CODEX_CONTEXT.md. Gli originali storici non erano presenti nella copia locale al riordino: vedere [archivio](../archivio/README.md). **Non sono uno schema di cablaggio verificato.** Identità e percorso nello [stato corrente](STATO_E_VERIFICHE.md#identità-e-percorso-scelto).

Il 12 novembre l'utente ha riferito la chiusura del ponte USB-OTG; le prove successive hanno ottenuto enumerazione FTDI e comunicazione MS42. Le foto, le misure e la sospensione dell'intervento descritte sotto sono osservazioni precedenti dell'11 novembre. Non attestano tensioni sotto carico o revisione PCB definitiva.

## Cavo diagnostico e scheda

### Foto della scheda e identificazione provvisoria

Nelle nuove foto dell'11 novembre 2026, [fronte](../photo_6026200826008768238_y.jpg) e [retro](../photo_6026200826008768239_y.jpg), si riconoscono il modulo ESP32-S3-WROOM-1 N16R8, RST/BOOT, la piazzola frontale `IN-OUT` e le porte posteriori etichettate `COM` e `USB`. Sul retro, sopra la porta `USB`, sono visibili due piazzole contrapposte accanto alla scritta `USB-OTG`: **apparivano separate, senza ponte di stagno nelle foto dell'11 novembre**. Si tratta di osservazione fotografica, non di misura di continuita. Layout e bridge CH343 sono compatibili con la famiglia **YD-ESP32-S3**; produttore effettivo e revisione PCB rimangono da confermare.

Il [repository del produttore VCC-GND](https://github.com/vcc-gnd/YD-ESP32-S3) descrive due USB-C e bridge CH343P. Lo schema di riferimento YD V1.4, [nel repository](https://github.com/vcc-gnd/YD-ESP32-S3/blob/main/5-public-YD-ESP32-S3-Hardware%20info/YD-ESP32-S3-SCH-V1.4.pdf) e [nella copia PDF consultabile](https://mischianti.org/wp-content/uploads/2023/08/YD-ESP32-S3-SCH-V1.4.pdf), distingue le piazzole `USB-OTG` e `IN-OUT`: non sono nomi intercambiabili. Questa corrispondenza è una pista per verificare l'alimentazione della porta, non autorizza a trasferire alla scheda fotografata collegamenti non riscontrati.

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

- [Layout e funzione delle porte](../Photo/Screenshot_20261111-105647.png) e [pinout fotografico](../Photo/Screenshot_20261111-105716.png): disposizione compatibile con la scheda fotografata dall'utente, con `IN-OUT`, RGB, due USB-C e modulo S3. Confermano la distinzione dichiarata fra porta nativa USB/OTG e bridge seriale, ma non identificano produttore/revisione del PCB.
- [Schema separato](../Photo/1613852601-56709597.jpg) e [schema nella descrizione](../Photo/Screenshot_20261111-105707.png): medesimo disegno a bassa risoluzione; non consente di ricostruire con affidabilità il collegamento del ponticello `USB-OTG` presente sul retro dell'esemplare. Non viene trattato come conferma della saldatura.
- [Specifiche generali](../Photo/Screenshot_20261111-105657.png) e [istruzioni di programmazione](../Photo/Screenshot_20261111-105723.png): la descrizione contiene anche riferimenti a ESP32-C3, non al modulo S3 fisicamente osservato; è materiale commerciale misto, non prova di una revisione diversa o di una scheda C3.

Nessuno dei sei file documenta il circuito interno del cavo BMW o la sua alimentazione USB. La presenza di diodi e il comportamento misurato sostengono l'ipotesi di alimentazione separata, ma a quella data la modifica era sospesa su richiesta dell'utente. Per risolvere il dubbio occorre la conferma del venditore sullo specifico PCB oppure uno schema leggibile che includa il ponticello; non sono state eseguite nuove misure, saldature o prove USB.

### Informazioni precedenti sul cavo

Il precedente contesto riporta che il cavo BMW USB-K+DCAN con FT232R funziona con INPA; rimane da verificare quali linee del connettore BMW siano esposte contemporaneamente dal cavo e dall'adattatore. Su Linux era normalmente `/dev/ttyUSB0`, distinto dalla `/dev/ttyACM0` QinHeng della scheda. Nessuno di questi nomi porta è fisso su altri PC.

La scheda è descritta come ESP32-S3 QFN56 revisione v0.2, 240 MHz dual core, quarzo 40 MHz, flash 16 MB e PSRAM embedded 8 MB (`AP_3v3` nel resoconto esptool). Il layout completo dei GPIO e l'alimentazione VBUS della porta OTG non sono stati verificati. Il resoconto precedente rimandava a uno ZIP storico per MAC e vecchi log integrali; tale ZIP non è presente nella copia locale, come precisato nell'archivio.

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
| Radio, connettore non identificato con certezza | 19 | Luci; l'appunto “+3,5 V” non è una misura verificata |

Gli appunti descrivono una coppia intrecciata giallo/marrone e giallo/nero come possibile CAN, senza assegnare con certezza H/L. CAN non risulta cablato nel progetto ed è fuori dall'MVP. L'affermazione generica iniziale che si possano inviare comandi CAN non descrive il firmware, che è listen-only.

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

La scelta/acquisto della scheda ESP32-S3 è superata dall'identificazione della N16R8. Il vecchio obiettivo “primo risultato sul display LCD” è stato sostituito dall'MVP con output PC. Display, marcia e LED sono gestiti nella [roadmap](../ROADMAP.md); i LED restano esplicitamente opzionali.

## LED della scheda

I piccoli LED TX/RX sono indicatori di attività seriale verso il PC: verde TX e blu RX è l'identificazione probabile riferita alla famiglia della scheda, non una mappa del PCB confermata. Non significano “ECU corretta” o “errore motore”. Il LED RGB quadrato non è pilotato dal probe attuale.

Il [repository YD-ESP32-S3](https://github.com/vcc-gnd/YD-ESP32-S3) indica UART TX GPIO43, RX GPIO44 e RGB GPIO48 per quella famiglia. Produttore e revisione dell'esemplare restano da confermare; non assegnare nuovi GPIO sulla sola base del colore osservato.
