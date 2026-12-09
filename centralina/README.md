# Centralina MS42 M52TUB20

Definizioni TunerPro, calibrazioni e note diagnostiche per la E46 320i `0110C6`. I [riferimenti MS4X](riferimenti/) comprendono gli ADX originali B25 e B28, i BIN pubblici usati nel confronto, lo ZIP con la definizione XDF v1.3 e la patchlist v1.7.1. I BIN sono copie locali escluse da Git. [Archivio MS4X](https://www.ms4x.net/index.php?title=Firmware_Files)

[Mappe di serie e ipotesi per l’erogazione](MAPPE_M52TUB20.md) · [Catalogo delle mappe modificate scaricate](mappe_modificate/README.md)

## Adattamenti carburante a 9600 baud

Il blocco di serie `12 05 0B 91 8D` a 9600 baud legge gli adattamenti carburante senza la patch di logging. Il riferimento diagnostico usa quattro valori big-endian, agli offset `0`, `2`, `4` e `6` dalla prima posizione dei dati. L’ordine è additivo B1 in ms, moltiplicativo B1 in %, additivo B2 in ms e moltiplicativo B2 in %. Le conversioni sono `raw × 0,004 − 131,072` per l’additivo e circa `raw × 0,001526 − 50` per il moltiplicativo. Il monitor attuale interroga soltanto `0B 03`. [Blocco adattamenti in MS420DS0](https://ms42-wiki.bimmerz.app/communication/ds2#_12-05-0b-91)

## Profilo candidato DS2 esteso per M52TUB20

Il [profilo ADX per B20 `0110C6`](Siemens_MS42_Extended_Log_v1.7_M52TUB20_0110C6_candidate.adx) è una definizione per TunerPro RT da verificare sulla E46 320i con la patch **DS2 Logging Feature Enhancement**. L'[originale B28 v1.7](riferimenti/Siemens_MS42_Extended_Log_v1.7_M52TUB28.adx) è conservato con SHA-256 `2bfe535bb6cc9e628b6ed740cc355794cbed1e3ef1dea46d460cb8446f7c8b46`. Il firmware del monitor usa il blocco analogico `0B 03`. [Riferimento del monitor](../docs/MS42.md#decoder-analogico) [ADX B28 MS4X](https://www.ms4x.net/index.php?title=File%3ASiemens_MS42_Extended_Log_v1.7_M52TUB28.adx) · [Patchlist MS4X](https://www.ms4x.net/index.php?title=TunerPro_MS42_Community_Patchlist#DS2_Logging_Extensions)

Il confronto XML fra gli ADX MS4X v1.7 B25 e B28 ha trovato differenze negli assi di 20 istogrammi e piena corrispondenza di comandi, offset e formule. Il candidato aggiorna quei 20 istogrammi e quello del film carburante, il cui asse del pedale differisce nei riferimenti B20. Gli assi provengono dalle calibrazioni pubbliche E46 B20 `0110C6` EU2 CATV ed EU3 e coincidono byte per byte fra le due. Gli istogrammi generali `MAFHISTORY` ed `ENGINELOAD8X8` conservano le griglie MS4X. [ADX B25 MS4X](https://www.ms4x.net/index.php?title=File%3ASiemens_MS42_Extended_Log_v1.7_M52TUB25.adx) · [Calibrazioni MS4X](https://www.ms4x.net/index.php?title=Firmware_Files) · [XDF 0110C6 512 KB v1.3](https://www.ms4x.net/wiki/File:Siemens_MS42_0110C6_ENG_512K_v1.3.zip)

Lo Z3 2.0 E36 e la E39 520i dei due BIN di confronto montano il `M52TUB20` con doppio VANOS. Dei 14 assi usati nel candidato, lo Z3 li conferma tutti e la E39 ne conferma 13. La E39 usa `130 mg/ciclo` al quarto punto del carico al minimo, dove le E46 e lo Z3 usano `150 mg/ciclo`. Anche i valori delle 12 mappe obiettivo VANOS di aspirazione e scarico a minimo, carico parziale e pieno carico coincidono fra E46 e Z3. Nella E39 cambiano quattro mappe a pieno carico. [BMW Z3 2.0](https://www.bmwgroup-classic.com/en/models/bmw-classics/product-description-page.ad-23-4.bmw-z3-roadster-2-0-e36.content.html) · [Manuale BMW sul doppio VANOS](https://bmwtechinfo.bmwgroup.com/tech_training_manual/ST501%20Engine%20Technology.pdf#page=107) · [BIN Z3 B20 EU3](https://www.ms4x.net/images/5/5f/Siemens_MS42_0110C6_E36Z3_M52TUB20_EU3.bin) · [BIN E39 520i EU3](https://www.ms4x.net/index.php?title=File%3ASiemens_MS42_0110C6_E39_M52TUB20_EU3.bin)

La conversione dalle tabelle asse collegate dell’XDF v1.3 conferma le griglie del candidato dopo la correzione da `35,2°` a `35,1°` del punto pedale nell’istogramma del film carburante. [Note XDF v1.3](https://github.com/ms4x-net/ms42#whats-new-in-v13)

| Istogrammi ADX | Tabella di riferimento XDF | Offset assi nel BIN da 512 KB, righe e colonne |
|---|---|---|
| Carico 16×16 | `ip_maf_1_diag__n__tps_av` | `0x48A3F`, `0x4923A` |
| Anticipo e ritardo da battito | `ip_iga_ron_91_pl_ivvt__n__maf` | `0x496BA`, `0x496E4` |
| VANOS aspirazione e scarico | `ip_cam_sp_tco_2_in_pl__n__maf_ivvt` | `0x49316`, `0x49338` |
| Iniezione e correzione lambda a carico parziale | `ip_ti_tco_2_pl_ivvt_1__n__maf` | `0x495A4`, `0x495C6` |
| Iniezione e correzione lambda al minimo | `ip_ti_tco_2_is_ivvt__n__maf` | `0x49120`, `0x49596` |
| Film carburante | `ip_ti_pvs__pvs__n` | `0x48D9E`, `0x48D88` |
| Carico per mappa di incrocio valvole (VO 1–8) | `ip_maf_vo_1__map__n`–`ip_maf_vo_8__map__n` | `0x49278`, `0x48AAF` |

L'ADX parte da 9600 baud con parità pari e richiede il passaggio a 125000 baud. Interroga la DME con `12 05 0B B0 AC` e attende `12 49 A0`, 69 byte di dati e un byte di checksum XOR, per 73 byte complessivi senza eco. Alla disconnessione richiede il ritorno a 9600 baud. La patch riusa un comando di serie che il file BMW `MS420DS0.prg` chiama `Kalttest`. Una risposta al comando `0B B0` va quindi identificata anche dalla lunghezza e dal layout prima di applicare l’ADX esteso. [Blocco di serie Kalttest](https://ms42-wiki.bimmerz.app/communication/ds2#_12-05-0b-b0) · [Logging con TunerPro RT](https://www.ms4x.net/index.php/TunerPro_Data_Logging)

La patch MS4X v1.7.1 conferma la lunghezza dichiarata `0x49` e scrive i due byte della sonda post-catalizzatore B2 fino all’offset dati `0x45`, che nel frame dichiarato è la posizione del checksum. Il candidato lascia disponibile la sonda post-catalizzatore B1. Il job BMW separato `STATUS_L_SONDE_2_H` permette di confrontare la B2 durante il collaudo. Il blocco esteso contiene gli integratori lambda B1 e B2 (STFT) e il fattore RON. La macro `READADAPTATION` delle definizioni MS4X richiama il blocco `0B 94` di configurazione DME. Gli adattamenti carburante si leggono dal blocco `0B 91` documentato sopra. [Patch v1.7.1](https://www.ms4x.net/index.php?title=File%3ASiemens_MS42_0110C6_Community_Patchlist_v1.7.1.xdf) · [Job diagnostici BMW](https://ms42-wiki.bimmerz.app/communication/ds2#job-table)

Per la validazione sulla DME della vettura servono una richiesta e una risposta DS2 grezze con baud ed eventuale eco. Dopo il controllo di lunghezza e XOR, il confronto parte da giri `0x06`, velocità `0x08` e acqua `0x10`, con offset relativi ai dati. Segue il riscontro dei canali aggiuntivi, in particolare la coda del frame delle sonde O₂. I grafici TestO pubblici di un B20 forniscono un riferimento per il VANOS. I log storici di questo progetto contengono frame analogici `12 26 A0` da 38 byte, incluso il file denominato `ms42-extended-ten-reads-2026-11-12.txt`. Resta da acquisire il frame esteso `12 49 A0` della vettura. [Grafici VANOS B20](https://bimmersport.co.nz/topic/56784-cam-sensor-fault-part-2/?tab=comments)
