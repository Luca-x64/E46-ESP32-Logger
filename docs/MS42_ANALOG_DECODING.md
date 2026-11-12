# Decoder analogico MS42

Contratto del [decoder puro](../include/ms42_analog.h), condiviso da probe e [CLI offline](../scripts/ms42_decode.cpp). Fonte delle conversioni: [BMW MS42 - standard.adx, Murray - BTS / ALDLdroid](https://github.com/ChrisHolmgaard/ALDLdroid/blob/main/BMW%20MS42%20-%20standard.adx).

## Formato accettato

Solo risposta alla richiesta `12 05 0B 03 1F`: frame senza eco lungo esattamente 38 byte, indirizzo `12`, lunghezza `26`, stato `A0`, XOR valido. Tre byte di intestazione, 34 di dati e checksum. Il chiamante deve associare il frame alla richiesta: il frame da solo non identifica ogni comando/versione ECU.

L'ADX riceve 43 byte con eco di 5 byte; dati a offset 8. Qui i dati iniziano a offset 3 del frame senza eco. La finestra ADX di 35 byte include il checksum, che non è interpretato come misura.

Output azzerato in caso di errore; controllare il risultato prima di usare i valori. Nessun taglio ai limiti grafici ADX o codice di sensore guasto inventato. Le parole a 16 bit sono big-endian e lette da `readBigEndian16`, evitando la macro Arduino `word`.

## Mappatura implementata

Offset da zero rispetto ai dati (aggiungere 3 per l'offset nel frame). `u16` indica due byte, MSB prima.

| Campo | Offset e formato | Conversione |
|---|---|---|
| RPM | 0, u16 | raw |
| Velocità | 2, byte | raw km/h |
| Pedale / farfalla | 3 / 4, byte | raw × 100 / 256 % |
| MAF | 5, u16 | raw × 0,25 kg/h |
| Aria / refrigerante | 7 / 8, byte | raw × 0,75 − 48 °C |
| Temperatura olio candidata | 9, byte | raw × 0,796078431 − 48 °C |
| Temperatura radiatore candidata | 10, byte | raw × 0,75 − 48 °C |
| Anticipo indicato | 11, byte | −raw × 0,375 + 72 gradi |
| Iniezione | 12, u16 | raw × 0,004 ms |
| Attuatore / duty minimo | 14 / 16, u16 | raw × 0,0015258789 % |
| Tensione ECU | 20, byte | raw × 0,10196078 V |
| Integratori STFT B1 / B2 | 21 / 23, u16 | raw × 0,0015258789 − 50 % |
| Quattro riscaldatori sonde | 25–28, byte | raw × 100 / 256 % |
| Carico | 29, u16 | raw × 0,021194781 mg/stroke |
| Ventola | 33, byte | raw, scala non assegnata |

Sono interpretazioni della definizione pubblica. Olio e radiatore restano candidati: non dimostrano che il sensore sia presente e correttamente interpretato sulla vettura. STFT è un integratore di carburazione, non rapporto lambda/AFR o tensione O2. Un valore nullo a motore spento non dimostra regolazione attiva. Carico mg/stroke non è carico OBD percentuale.

## Verifica delle misure

Prima cattura: 0 rpm / 21 °C confermati dall'utente, senza acquisizione INPA indipendente. Seconda: 0 rpm / 20,25 °C, output MCU e offline coincidenti. Gli RPM nulli non dimostrano il byte order sul veicolo; quello viene dalla fonte e dai test sintetici.

Per i dieci campioni estesi usare il [rapporto con correzione](MS42_EXTENDED_READINGS.md) e il [JSON rielaborato](../tests/data/ms42-extended-corrected-2026-11-12.json). Una successiva [lettura live del decoder corretto](../tests/data/ms42-fixed-live-verification-2026-11-12.json) ha confermato tutti i 23 campi numerici stampati rispetto alla CLI, alla precisione della console. Il confronto verifica la coerenza del decoder, non la taratura dei sensori. Stato completo e test nello [stato corrente](STATO_E_VERIFICHE.md).

## Campi non disponibili

Il blocco scelto non espone AFR, tensioni O2 o pressione olio numerica. Knock/adattamenti non decodificati: la definizione contiene offset che richiedono ulteriori verifiche.

Per il M52TU di serie si distingue il pressostato olio da un trasduttore che misuri bar: lo stato dell'interruttore, se disponibile via diagnostica, resta da identificare e non è mappato qui. Una misura numerica richiede un sensore di pressione adatto; non si ricava dalla temperatura olio. Riferimento tecnico già consultato: [procedura BMW TIS M52TU per verifica della pressione](https://workshop-manuals.com/bmw/5_series_e39/523i_m52tu_sal/2_repair_instructions/11__engine_%28m52tu%29/40__oil_supply/1_ra__checking_engine_oil_pressure/).

Compilazione, CLI ed esempio riproducibile nella [guida](GUIDA_UTENTE.md#test-e-decodifica-senza-auto). Il decoder non comunica con l'auto.

## Ricerca mirata dei campi mancanti — 12 novembre 2026

Ricerca completata offline, senza inviare altri servizi alla vettura. Non è emersa una definizione completa e verificabile di richiesta, risposta, offset e conversioni per aggiungere O2 o stato pressostato alla nostra lista consentita.

| Segnale | Riscontro | Decisione |
|---|---|---|
| Tensioni O2 | Il materiale formativo BMW MS42 descrive sonde Bosch LSH25, 0–800 mV, pre/post catalizzatore. La definizione ADX standard consultata non mappa queste tensioni | Non ricavare AFR dalla tensione né STFT dal rapporto lambda; servono definizione diagnostica e cattura specifiche |
| Olio e radiatore | Lo schema funzionale BMW include sensore temperatura olio e sensore uscita radiatore | Esistenza nella famiglia supportata dalla fonte; i nostri offset/conversioni restano candidati da confrontare sulla vettura |
| Pressostato olio | La mappa MS4X distingue ingresso binario olio X60003/26 e uscita verso quadro X60004/11 | Indizio che lo stato possa essere esposto, non prova di un servizio DS2; nessuna misura in bar disponibile |
| Logging esteso MS4X | Gli autori descrivono una modifica firmware per aggiungere, fra gli altri, le tensioni O2 posteriori | Non è un comando aggiuntivo garantito sulla DME di serie; nessuna patch o cambio baud introdotti |

Fonti consultate: [BMW, Engine Management Systems MS42, pagine 18–20 (copia del documento formativo)](https://www.hc.lv/inc/Upload/news_290/File/SEIMENS_MS_420_ENGINE_CONTROL_SYSTEM.pdf), [pinout MS4X](https://www.ms4x.net/index.php?title=Siemens_MS42_Pinout), [logging extensions degli autori MS4X](https://www.ms4x.net/index.php?title=TunerPro_MS42_Community_Patchlist), [ADX standard](https://github.com/ChrisHolmgaard/ALDLdroid/blob/main/BMW%20MS42%20-%20standard.adx). La pagina della patchlist era disponibile nei risultati indicizzati; apertura diretta restituita 403.

Consultati anche [DS2.h](https://github.com/handmade0octopus/ds2/blob/master/src/DS2.h), [BasicExample](https://github.com/handmade0octopus/ds2/blob/master/examples/BasicExample/BasicExample.ino) e [ds2.py](https://github.com/oleavr/bmw-coding/blob/master/ds2.py): descrivono trasporto, identificazione o valori generali, senza completare le mappe richieste.

Prossimo materiale utile: analisi offline del programma diagnostico `MS420DS0.PRG` della propria installazione e della variante ECU, oppure una cattura documentata. Non occorre aprire INPA per analizzare un file. Il file non è stato trovato nei tre percorsi standard controllati (`C:/EDIABAS/ECU`, `C:/EC-APPS/EDIABAS/ECU`, `C:/BMW Standard Tools/EDIABAS/ECU`); questo non prova che sia assente da tutto il PC. Non è stato eseguito alcun job EDIABAS o scanner. Prima di aggiungere un servizio occorrono richiesta esatta, tipo sola lettura, layout, maschere/polarità e test su fixture.
