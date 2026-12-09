# Mappe ed erogazione del M52TUB20 0110C6

Riferimento per la BMW E46 320i 2.0 da 150 CV con MS42 e cambio manuale, assumendo aspirazione e motore di serie. I dati sono estratti dai BIN E46 EU3 ed EU2 CATV con l’XDF inglese v1.3 per immagini da 512 KB. Gli offset sono relativi al file da 512 KB. Per sviluppare una calibrazione sulla vettura, la base è la lettura del suo BIN con versione software `0110C6`. [File di riferimento locali](riferimenti/) · [BIN MS4X](https://ms4x.net/index.php?title=Firmware_Files) · [XDF MS42 v1.3](https://github.com/ms4x-net/ms42)

## DISA

| Tabella o parametro XDF | Offset | Dato di serie E46 |
|---|---|---|
| `id_vim_fl__n_vim` | `0x4F419` | Pieno carico, comando `1` da 800 a 3.800 giri/min e `0` da 4.100 a 6.100 sui punti della tabella |
| `id_vim_pl__n_vim__maf` | `0x4F3E9` | Carico parziale, griglia 8 × 6 su giri e massa aria per ciclo |
| `id_pvs_fl_vim__n_vim` | `0x4F439` | Soglia pedale per selezionare la tabella DISA di pieno carico, circa 50–67° lungo l’asse giri |
| `ip_n_vim_tia__tia` | `0x4AF90` | Correzione in giri/min per temperatura aria, da +120 a 0 °C a −160 a circa 70 °C, con zero a 30 °C |
| `c_n_hys_vim` e `c_maf_hys_vim` | `0x486E8`, `0x482AD` | Isteresi configurate a 32 giri/min e circa 21,79 mg/ciclo |

Questi valori coincidono fra E46 EU3, E46 EU2 CATV, Z3 2.0 EU3 ed E39 520i EU3. A carico parziale e sui punti a 1.600 e 2.400 giri/min, la tabella ha `0` nelle colonne da 100 e 150 mg/ciclo e `1` da 200 a 400 mg/ciclo. Da 3.000 giri/min le sei colonne valgono `0`. I punti della tabella vanno distinti dall’istante di commutazione sulla vettura. Il manuale BMW descrive la farfalla DISA chiusa ai bassi e medi regimi e aperta agli alti. [Manuale tecnico BMW E46](https://studyres.com/doc/24476871/bmw-e46-complete-vehicle-manual?page=21) · [Funzioni MS42](https://www.ms4x.net/wiki/Siemens_MS42)

Per un calo di coppia vicino alla commutazione, il confronto utile è ripetere sul banco la stessa zona con i due stati della DISA, a pari apertura farfalla e con temperatura aria simile. Il punto in cui le curve di coppia si incrociano dà una base per scegliere la commutazione. Prima serve verificare che la valvola e il comando a depressione eseguano effettivamente il passaggio. Il bit DISA in diagnosi consente di correlare il comando con la curva di coppia. [Dati digitali di serie MS42](https://ms42-wiki.bimmerz.app/communication/ds2)

## Doppio VANOS

Le tabelle a motore caldo sono `ip_cam_sp_tco_2_in_fl__n` e `ip_cam_sp_tco_2_ex_fl__n` a pieno carico, rispettivamente agli offset `0x4DAE0` e `0x4DAD0`. Le corrispondenti `ip_cam_sp_tco_2_in_pl__n__maf_ivvt` e `ip_cam_sp_tco_2_ex_pl__n__maf_ivvt` usano giri e carico filtrato ai parziali. I numeri sotto sono angoli obiettivo in gradi di albero motore secondo la convenzione XDF.

| Giri/min | E46 aspirazione | E46 scarico | E39 aspirazione | E39 scarico |
|---:|---:|---:|---:|---:|
| 2.500 | 79,875° | −96,000° | 79,875° | −96,000° |
| 3.000 | 82,875° | −93,000° | 80,625° | −90,750° |
| 3.250 | 84,000° | −93,000° | 81,375° | −93,000° |
| 3.600 | 97,875° | −97,125° | 93,000° | −97,125° |
| 4.000 | 102,000° | −97,875° | 102,000° | −97,875° |
| 4.500 | 96,000° | −102,000° | 94,500° | −102,000° |
| 5.000 | 105,000° | −106,125° | 105,000° | −106,125° |
| 6.000 | 121,500° | −106,125° | 121,500° | −106,125° |

La E46 EU2 CATV e lo Z3 replicano i valori della E46 EU3 in queste tabelle. La E39 condivide le tabelle al minimo e ai parziali e cambia alcuni punti a pieno carico. Le differenze E39 fra 3.000 e 3.600 giri/min sono spunti da isolare al banco. Con il blocco BMW `0B 90` si possono prima confrontare gli angoli obiettivo e reali di aspirazione e scarico a motore caldo. Se gli angoli reali tardano a seguire la richiesta, la priorità è capire la risposta del sistema VANOS. [Letture VANOS di serie](https://ms42-wiki.bimmerz.app/communication/ds2#_12-05-0b-90) · [Grafici TestO di un M52TUB20](https://bimmersport.co.nz/topic/56784-cam-sensor-fault-part-2/?tab=comments)

## Anticipo, carburante e pedale

Le tabelle base di anticipo a caldo `ip_iga_ron_91_pl_ivvt__n__maf` (`0x4EDD2`) e `ip_iga_ron_98_pl_ivvt__n__maf` (`0x4EF12`) coincidono in tutti e quattro i BIN B20. La DME interpola tra le due secondo il fattore di adattamento RON. Esempi a circa 430 mg/ciclo di carico filtrato di accensione. [Strategia di accensione MS42](https://www.ms4x.net/index.php?title=Siemens_MS42#Ignition)

| Giri/min | Base RON 91 | Base RON 98 |
|---:|---:|---:|
| 2.500 | 10,500° | 16,500° |
| 3.600 | 13,875° | 18,000° |
| 4.000 | 14,250° | 18,000° |
| 6.000 | 18,375° | 21,375° |

- **Anticipo.** Una prima prova con 98 RON e calibrazione di serie permette di osservare adattamento RON, anticipo effettivo e ritardo da battito per cilindro. Confronta la coppia negli stessi punti di regime e carico. Una zona dove l’anticipo si ritira già sotto carico richiede un riscontro prima di aggiungerne. [Metodo al banco e rilevamento battito](https://www.hpacademy.com/courses/practical-standalone-tuning/haltech-elite-step-8-steady-state-ignition-tuning/)
- **Carburante.** `ip_ti_fl__n` (`0x4E663`) è l’arricchimento a pieno carico. Anche quando l’XDF lo visualizza come lambda, resta un valore di calibrazione. Per misurare la miscela effettiva al banco serve una sonda a banda larga. Nei regimi a circuito chiuso, STFT e adattamenti `0B 91` aiutano a stabilire la condizione di partenza. [Arricchimento MS42](https://www.ms4x.net/wiki/Siemens_MS42#Full_Load_Enrichment) · [Adattamenti a 9600 baud](README.md#adattamenti-carburante-a-9600-baud)
- **Pedale.** `ip_tps_sp_pvs_tco_2__pvs__n` (`0x4AE54`) riguarda la risposta a caldo. L’MDK combina azionamento elettrico e cavo, con apertura meccanica nella zona alta del pedale. Per valutare la progressività ai parziali, confronta pedale, farfalla effettiva e coppia. Una risposta più pronta a parità di corsa del pedale può cambiare la sensazione di guida anche a coppia massima identica. [Descrizione BMW dell’MDK](https://charm.li/BMW/1999/323i%20%28E46%29%20L6-2494cc%202.5L%20DOHC%20%28M52%20TU%29/Repair%20and%20Diagnosis/Powertrain%20Management/Computers%20and%20Control%20Systems/Electronic%20Throttle%20Actuator/Description%20and%20Operation/Siemens%20MDK%20MS42.0%20Functional%20Description/Intake%20Air%20Flow%20Control/)

## Riscontri pubblici su B20

- Il confronto TestO pubblicato da NZ00Z3 su uno Z3 M52TUB20 non ha rilevato un miglioramento con il collettore M54B25. L’autore ha usato il MAF come indicatore e ha ottenuto un esito diverso sul B25. [Prova di NZ00Z3](https://zroadster.org/threads/m52-manifold-swap.24569/page-3)
- Un preparatore ha pubblicato un risultato su E46 320i M52TUB20 con DET3. Usa una gestione accessoria e il post non pubblica un BIN `0110C6` o un confronto utilizzabile per isolare le singole mappe. [Esperienza BMW Sport](https://www.bmw-sport.pl/viewtopic.php?f=8&start=200&t=62817)
- Le offerte commerciali danno valori diversi. ECUFILES indica 155 hp e 200 Nm. CSC indica 165 hp e 208 Nm e abbina al B20 una Bosch ME9. Nelle fonti consultate mancano curve prima/dopo sullo stesso B20 aspirato con hardware di serie. [Scheda ECUFILES](https://ecufiles.com/chip-tuning/cars/bmw/3-serie/e46-1998-2005/320i-150hp/) · [Scheda CSC](https://www.cscmotors.com/remapping-stats/BMW/3-series/e46-1998-2005/320i-150hp-1035)
- Il BIN TorqueX generato dalla base MS4X E46 EU3 `0110C6` consente di confrontare le modifiche a due tabelle d’anticipo e due di risposta pedale. È stato verificato byte per byte e resta da provare al banco. [Stage 1 TorqueX per il B20](mappe_modificate/README.md#e46-320i-b20-ms42-0110c6-stage-1-torquex)

Sulla E46 del progetto partirei da una curva di riferimento di coppia fra 2.000 e 4.500 giri/min, con VANOS richiesto e reale, stato DISA, farfalla, lambda misurata e ritardo da battito. Se compare un avvallamento vicino al cambio DISA, isolerei quella transizione. Se è più ampio e gli alberi seguono il comando, confronterei gli obiettivi VANOS al banco. Valuterei l’anticipo dopo avere stabilito fasatura e miscela della prova.
