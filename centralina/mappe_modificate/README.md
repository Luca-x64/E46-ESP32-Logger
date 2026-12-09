# Mappe MS42 scaricate per confronto

L’archivio contiene 14 BIN modificati, tre BIN di riferimento e l’XDF necessario per leggere il B20 `0110AD`. Lo Stage 1 TorqueX usa la calibrazione pubblica E46 B20 `0110C6`. Gli indirizzi della calibrazione cambiano fra `0110AD` e `0110C6`. Le revisioni E85 Hatrix riguardano il B25. I BIN locali sono esclusi da Git. [Calibrazioni di serie e dati della vettura](../MAPPE_M52TUB20.md) · [Versioni e compatibilità MS4X](https://www.ms4x.net/wiki/First_steps_and_requirements)

## E46 320i B20, MS42 `0110C6` Stage 1 TorqueX

Il generatore ha lavorato sul [BIN pubblico MS4X E46 EU3 da 512 KiB](../riferimenti/Siemens_MS42_0110C6_E46_M52TUB20_EU3.bin), dataset `91C6122G`. Ho scelto il profilo RON 98 e richiesto fino a +1,5° di anticipo. Il generatore aggiunge la modifica della risposta pedale. [Stage 1 TorqueX scaricato](B20_0110C6_torquex/MS42_0110C6_M52TUB20_E46_EU3_TorqueX_Stage1_RON98.bin) · [Manifest del generatore](B20_0110C6_torquex/TorqueX_Stage1_manifest.json) · [TorqueX MS42](https://gen.torquex.live/ms42-stage1.html)

| Tabella | Celle cambiate | Differenze rispetto alla base |
| --- | ---: | --- |
| `ip_iga_ron_98_pl_ivvt__n__maf` | 120 su 320 | Da +0,375° a +1,125° di anticipo nella mappa base RON 98. |
| `ip_iga_optm_tco_2__n__maf` | 48 su 192 | Da +0,375° a +1,125° nella tabella di anticipo ottimale a caldo. |
| `ip_tps_sp_pvs_tco_1__pvs__n` | 85 su 144 | Aumenta l’apertura farfalla richiesta nelle celle modificate della mappa pedale a freddo. |
| `ip_tps_sp_pvs_tco_2__pvs__n` | 85 su 144 | Aumenta l’apertura farfalla richiesta nelle celle modificate della mappa pedale a caldo. |

Il confronto con l’XDF MS4X v1.3 trova **510 byte diversi** nell’area di calibrazione. Quattro tabelle spiegano 508 byte, il CRC16 i due rimanenti. Il CRC ricalcolato è `0xB269` e coincide con il valore nel file. VANOS, DISA, iniezione e limitatori coincidono con la base. Il file è un riferimento per confronto e non è stato provato al banco o sulla vettura. [XDF MS42 v1.3](https://github.com/ms4x-net/ms42) · [Posizione del CRC MS42](https://www.ms4x.net/wiki/Siemens_MS42#Checksums)

## E46 320i B20, MS42 `0110AD`

| File | Descrizione |
|---|---|
| [320G0329.bin](B20_0110AD/320G0329.bin) | File modificato da 512 KiB, identificativo `84AD120F`. Il confronto trova **+3,75° di anticipo** in 288 celle su 320 della base RON 91, in tutte le 320 della base RON 98 e in tutte le 320 della base a freddo a carico parziale e pieno. |
| [320-0329-stock.bin](B20_0110AD/320-0329-stock.bin) | Riferimento da 512 KiB pubblicato nello stesso archivio come `320-0329.nor`, con lo stesso identificativo e identico programma al di fuori della calibrazione. |
| [ECUEdit 320i modificato](B20_0110AD/ecuedit-320i-0110AD-tuned.bin) | BIN da 512 KiB, identificativo `84AD120F`, pubblicato come `MS42 Tuned + 7000RPM.bin`. Ripete gli aumenti d’anticipo del BIN TorqueCloud e modifica due tabelle dei limitatori del cambio manuale e `c_vs_max_fl`. |
| [ECUEdit 320i riferimento](B20_0110AD/ecuedit-320i-0110AD-riferimento.bin) | BIN da 512 KiB pubblicato nello stesso archivio come `Virgin MS42 320i 01100AD.bin`. La sua area di calibrazione coincide con il riferimento TorqueCloud. |
| [XDF MS42 0110AD 512 KiB](B20_0110AD/MS42_01100AD_ENG_512KB.zip) | Definizione TunerPro inglese usata per identificare le celle cambiate. |

Nel file TorqueCloud ci sono 930 byte diversi rispetto al suo riferimento. L’XDF assegna 928 byte alle tre tabelle d’anticipo e i due restanti cadono nella posizione del checksum di calibrazione. [Directory sorgente 320MS42](https://torquecloud.org/ECU_Files/BMW%20Tuning%20Files/320MS42/) · [Identificativo `84AD120F`](https://solutions.ecuhard.com/bmw-mini/ms42/0110ad-84ad120f/29511.html) · [Definizione MS4X](https://www.ms4x.net/wiki/File:MS42_01100AD_ENG_512KB.zip)

Nel file ECUEdit ci sono 937 byte diversi rispetto al suo riferimento, tutti nell’area di calibrazione. Oltre all’anticipo, le sei celle di `id_n_max_max_mt__nvs` e `id_n_max_mt__nvs` diventano 7.008 giri/min e `c_vs_max_fl` passa da 250 a 255 km/h. Entrambe le fonti condividono i file senza misure al banco o dati sul battito. VANOS, DISA e iniezione coincidono con i rispettivi riferimenti. [Discussione ECUEdit e archivio condiviso dall’autore](https://www.ecuedit.com/bmw-ms42-siemens-tuning-how-2-t15657)

## E46 323i B25, MS42 `0110C6`

Calibrazioni parziali da 32 KiB pubblicate da Maël Le Garrec. La tabella riassume le differenze byte per byte rispetto alla revisione indicata, usando l’XDF MS42 v1.3. Le tabelle obiettivo VANOS, le tabelle DISA di commutazione e le mappe base RON 91/98 coincidono con il riferimento di serie in tutte le versioni. Alcune revisioni cambiano invece le soglie pedale che fanno selezionare le tabelle di pieno carico. [Sorgenti e note Hatrix, commit `1ee8ba1`](https://github.com/Mael-Le-Garrec/E46/tree/1ee8ba1ffcc3f2aa706200644b9c1914f9d52bbf) · [XDF MS42 v1.3](https://github.com/ms4x-net/ms42)

| File | Base di confronto | Differenze principali |
|---|---|---|
| [Stock Hatrix](B25_0110C6_hatrix/MS42_0110C6_32KB_stock_hatrix.bin) | Serie | Lettura originale della 323i dell’autore, identificativo `84C3220G`. |
| [Test 1](B25_0110C6_hatrix/MS42_0110C6_32KB_hatrix_test_1.bin) | Stock | Prova di scrittura con limitatori di giri ridotti e parametro di velocità della farfalla modificato. |
| [E85 v0.1](B25_0110C6_hatrix/MS42_0110C6_32KB_hatrix_E85_V0.1.bin) | Stock | Prima conversione E85. Cambia iniezione, avviamento, adattamenti carburante, limitatori, soglie del pieno carico e indicazione dei consumi. |
| [E85 v0.2](B25_0110C6_hatrix/MS42_0110C6_32KB_hatrix_E85_V0.2.bin) | v0.1 | Ripristina la correzione di serie dell’indicatore dei consumi. |
| [E85 v0.3](B25_0110C6_hatrix/MS42_0110C6_32KB_hatrix_E85_V0.3.bin) | v0.2 | Modifica la tabella d’iniezione basata su pedale e giri `ip_ti_pvs__pvs__n`. |
| [E85 v0.4](B25_0110C6_hatrix/MS42_0110C6_32KB_hatrix_E85_V0.4.bin) | v0.3 | Cambia l’iniezione di base e le tabelle a carico parziale di entrambi i banchi con una correzione dipendente dal carico. |
| [E85 v0.5](B25_0110C6_hatrix/MS42_0110C6_32KB_hatrix_E85_V0.5.bin) | v0.3 | Riprende la v0.3 e modifica i limiti dell’adattamento carburante moltiplicativo. |
| [E85 v0.6](B25_0110C6_hatrix/MS42_0110C6_32KB_hatrix_E85_V0.6.bin) | v0.5 | Ripristina le soglie pedale originali di pieno carico e cambia il fattore di arricchimento associato. |
| [E85 v0.7](B25_0110C6_hatrix/MS42_0110C6_32KB_hatrix_E85_V0.7.bin) | v0.6 | Cambia i limitatori di giri per manuale, automatico e guasto del segnale velocità. |
| [E85 v0.8](B25_0110C6_hatrix/MS42_0110C6_32KB_hatrix_E85_V0.8.bin) | v0.7 | Ripristina limitatori e fattore di arricchimento a pieno carico di serie. |
| [E85 v0.9](B25_0110C6_hatrix/MS42_0110C6_32KB_hatrix_E85_V0.9.bin) | v0.8 | Modifica l’arricchimento dopo l’avviamento. |
| [E85 v0.10](B25_0110C6_hatrix/MS42_0110C6_32KB_hatrix_E85_V0.10.bin) | v0.9 | Ritocca l’iniezione di base, ai parziali, al minimo e nella tabella pedale/giri. |

## File B20 `0110C6` a catalogo

| Fornitore | Stage 1 | Stage 2 | Riscontro |
| --- | --- | --- | --- |
| Soluciones ECU Files | `9FEE.Stage1` | `8928.Stage2` | Entrambi a catalogo per E46 320i benzina 110,3 kW, Siemens `5WK9037`, software `01100C6010000` e originale `49BF.Original`. La pagina generica risulta esaurita. [Catalogo](https://www.solucionesecufiles.com/producto/reprogramacion-bmw/) |
| ECUHARD | **40 €**. Il progetto completato `#1577` riporta revisione 10, 512 KiB e driver `B20_31FA`. | **80 €**. La scheda `0110C6 84C3120G` offre l’operazione, con descrizione generica per hardware modificato. | [Progetto #1577](https://solutions.ecuhard.com/bmw-mini/ms42/0110c6-7500255-5wk9037-0401841360/1577.html) · [Tariffe](https://solutions.ecuhard.com/original-files/bmw-mini/ms42/0110c6-84c3120g/22683.html) |
| Remap File Warehouse | Scheda MS42 con software `01100C6010000`. | Scheda con `5WK9037` nel campo software. | Per lo Stage 2 manca il riscontro della versione di calibrazione. [Stage 1](https://remapfilewarehouse.com/bmw/320i/siemens-continental-ms42-01100c6010000/stage-1/) · [Stage 2](https://www.remapfilewarehouse.com/bmw/320i/siemens-continental-ms42-5wk9037/stage-2/) |
| ECUFILES | **84 €** per hardware di serie. Dichiara 150 → 155 hp e 190 → 200 Nm. | **126 €** per la taratura base con hardware modificato. | Offerta per M52TUB20 con versione software non specificata. [Scheda 320i 150 hp](https://ecufiles.com/chip-tuning/cars/bmw/3-serie/e46-1998-2005/320i-150hp/) |

Le schede commerciali consultate non pubblicano il BIN modificato né il dettaglio delle tabelle VANOS, DISA o anticipi. Per un riferimento gratuito vedi lo [Stage 1 TorqueX generato per il B20 `0110C6`](#e46-320i-b20-ms42-0110c6-stage-1-torquex).

## Discussioni sul M52TUB20

- **BMWPassion**. Un proprietario di E46 320i 150 CV del 2000 riporta un preventivo di 400 € con promessa di +13 CV. Nella discussione il guadagno non è documentato al banco. [Rimappatura centralina](https://www.bmwpassion.com/forum/threads/rimappatura-centralina.53423/)
- **E46Fanatics**. Discussione su una 320Ci 2000 M52TUB20 con aspirazione, camme e collettori da modificare. Le cifre nelle risposte sono stime per il progetto proposto. [M52TUB20 HP increase?](https://www.e46fanatics.com/threads/m52tub20-hp-increase.1343252/)
- **ZRoadster**. Un utente confronta i log TestO a pieno carico di una Z3 2.0 M52TUB20 prima e dopo il montaggio del collettore d’aspirazione M54B25. Nei log non osserva un beneficio. [M52 manifold swap, messaggio #50](https://zroadster.org/threads/m52-manifold-swap.24569/page-3)
