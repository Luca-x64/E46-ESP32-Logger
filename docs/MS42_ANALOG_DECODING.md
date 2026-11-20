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

### Ricontrollo online delle temperature — 16 novembre 2026

Ricontrollata la [definizione ADX degli autori](https://raw.githubusercontent.com/ChrisHolmgaard/ALDLdroid/main/BMW%20MS42%20-%20standard.adx), per la richiesta `12 05 0B 03 1F`. Gli indici sotto partono da zero; tutti i campi sono byte unsigned.

| Temperatura | Offset dati ADX | Indice nel frame senza eco | Conversione °C |
|---|---|---|---|
| Aria aspirata | `0x07` | 10 (`0x0A`) | raw × 0,75 − 48 |
| Acqua motore | `0x08` | 11 (`0x0B`) | raw × 0,75 − 48 |
| Olio | `0x09` | 12 (`0x0C`) | raw × 0,796078431 − 48 |
| Acqua uscita radiatore | `0x0A` | 13 (`0x0D`) | raw × 0,75 − 48 |

Con eco della richiesta incluso, aggiungere altri cinque byte agli indici del frame. Il decoder C++ e il registratore PC già distinguono questi campi; acqua motore e uscita radiatore sono già trasmesse in console, salvate nei CSV e disponibili nei grafici. La pagina selezionabile `temperature` include ora anche l'uscita radiatore, prima visibile soltanto nel riepilogo generale e nei grafici.

Questa verifica conferma la corrispondenza con la definizione pubblica, non una validazione indipendente sulla specifica vettura né la precisione del sensore. Le qualifiche di olio e radiatore restano invariate. Nessun nuovo comando diagnostico è necessario.

Non è stata verificata la disponibilità della temperatura olio nelle schermate della specifica installazione INPA dell'utente: il confronto con INPA resta un'opzione solo se quel parametro è effettivamente esposto, non un prerequisito già accertato.

### Catture precedenti

Prima cattura: 0 rpm / 21 °C confermati dall'utente, senza acquisizione INPA indipendente. Seconda: 0 rpm / 20,25 °C, output MCU e offline coincidenti. Gli RPM nulli non dimostrano il byte order sul veicolo; quello viene dalla fonte e dai test sintetici.

Per i dieci campioni estesi usare il [rapporto con correzione](MS42_ANALOG_DECODING.md#dieci-letture-estese--12-novembre-2026) e il [JSON rielaborato](evidenze/ms42-extended-corrected-2026-11-12.json). Una successiva [lettura live del decoder corretto](evidenze/ms42-fixed-live-verification-2026-11-12.json) ha confermato tutti i 23 campi numerici stampati rispetto alla CLI, alla precisione della console. Il confronto verifica la coerenza del decoder, non la taratura dei sensori. Stato completo e test nello [stato corrente](STATO_E_VERIFICHE.md).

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


## Dieci letture estese — 12 novembre 2026

Eseguite su autorizzazione dell'utente, che ha confermato quadro acceso, motore spento e collegamenti invariati. Dieci comandi espliciti READ_MS42, distanziati di almeno 1,1 secondi dal PC. Risultato: dieci risposte positive A0 da 38 byte, checksum verificati offline; 50 byte TX e 430 byte RX (incluse le eco), zero errori UART/USB, overflow o pacchetti malformati. Nessun avvio motore o confronto INPA.

### Risultati corretti

I valori sono interpretazioni della risposta analogica secondo la [definizione MS42 ADX](https://github.com/ChrisHolmgaard/ALDLdroid/blob/main/BMW%20MS42%20-%20standard.adx). Le temperature olio/radiatore e gli altri campi aggiunti non sono stati confermati indipendentemente sul veicolo. I dati a motore spento non dimostrano comportamento, regolazione o misure in funzionamento.

| Campo | Intervallo nei 10 campioni | Qualifica |
|---|---|---|
| Giri | 0 rpm | Motore spento confermato dall'utente |
| Velocita | 0 km/h | Interpretazione ADX |
| Refrigerante | 20,25-21,00 C | Stessa mappatura delle prove precedenti |
| Aria aspirata | 20,25-21,00 C | Interpretazione ADX |
| Campo temperatura olio | 18,871 C | Candidato: non prova sensore o misura olio reale |
| Campo uscita radiatore | 20,25 C | Candidato da confermare |
| Tensione riportata ECU | 11,522 V | Non misura indipendente ai morsetti |
| Integratore lambda/STFT bancata 1 | circa 0% | Raw 8000, correzione carburazione |
| Integratore lambda/STFT bancata 2 | circa 0% | Raw 8000, correzione carburazione |
| Riscaldamento sonde pre/post, entrambe bancate | 0% | Quattro campi ADX, non tensione delle sonde |
| MAF | 0 kg/h | Corretto offline dai byte grezzi |
| Tempo iniezione | 0 ms | Corretto offline dai byte grezzi |
| Carico | 0 mg/ciclo | Campo ADX mg/stk, non percentuale OBD |
| Pedale e farfalla | 0% | Due campi ADX |
| Anticipo indicato | 6 gradi | Non un evento di accensione osservato a motore spento |
| Campo attuatore minimo | 8,50-8,54% | Interpretazione ADX, non comando inviato |
| Campo duty minimo | 56,14-56,27% | Interpretazione ADX, non comando inviato |
| Ventola | raw 0 | Nessuna scala percentuale inventata |

Il blocco non espone una misura diretta del rapporto lambda/AFR o delle tensioni O2. Gli integratori delle due bancate non vanno presentati come lambda=1. Anche uno 0% stabile a motore spento non dimostra che le sonde o la regolazione siano attive. Non sono stati cercati altri comandi diagnostici. Campi knock/adattamento non decodificati: la fonte contiene mappature che richiedono ulteriore verifica (in particolare offset sovrapposti per i due knock).

### Correzione del decoder durante l'analisi

Il primo firmware esteso usava un helper chiamato `word`. Arduino.h definisce `word(...)` come macro `makeWord(...)`: le chiamate venivano quindi trasformate in conversioni dell'offset stesso. Erano errati i valori multibyte stampati per MAF, iniezione, integratori, minimo e carico. RPM (decodificato direttamente), campi a un byte, pacchetti grezzi e checksum non erano coinvolti.

Corretto il nome in `readBigEndian16`. Aggiunto al test host il contesto con la stessa macro Arduino, cosi da rilevare una regressione che i precedenti test desktop senza macro non coprivano. Le dieci catture sono state rielaborate con il decoder C++ corretto e confrontate con formule indipendenti Python per i campi coinvolti. **Le righe derivate originarie dei campi interessati non sono evidenza valida: usare il risultato corretto.** I log originali restano integri per tracciabilita.

Build corretta SUCCESS, RAM 19532 byte, programma 315553 byte. Test: 16 FTDI, 982 host/mock, 47 DS2 e 61 analogici passati. Firmware corretto caricato con hash esptool verificati; boot su COM5 pronto e tx=0. Non sono state inviate nuove richieste dopo la correzione: i valori corretti di questa sessione provengono dalla rielaborazione offline delle dieci risposte, non da una nuova cattura on-device.

### Artefatti

- [Log originale del ciclo](../logs/reference/ms42-extended-ten-reads-2026-11-12.txt).
- [Dieci frame e output originale, inclusi i campi derivati errati](evidenze/ms42-extended-ten-reads-2026-11-12.json).
- [Risultati corretti e intervalli](evidenze/ms42-extended-corrected-2026-11-12.json).

I log di upload e avvio sono stati eliminati nella pulizia del 13 novembre; restano il ciclo grezzo e i rapporti numerici della prova.
