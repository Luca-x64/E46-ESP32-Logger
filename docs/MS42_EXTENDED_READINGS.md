# MS42: dieci letture analogiche estese - 12 novembre 2026

Eseguite su autorizzazione dell'utente, che ha confermato quadro acceso, motore spento e collegamenti invariati. Dieci comandi espliciti READ_MS42, distanziati di almeno 1,1 secondi dal PC. Risultato: dieci risposte positive A0 da 38 byte, checksum verificati offline; 50 byte TX e 430 byte RX (incluse le eco), zero errori UART/USB, overflow o pacchetti malformati. Nessun avvio motore o confronto INPA.

## Risultati corretti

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

## Correzione del decoder durante l'analisi

Il primo firmware esteso usava un helper chiamato `word`. Arduino.h definisce `word(...)` come macro `makeWord(...)`: le chiamate venivano quindi trasformate in conversioni dell'offset stesso. Erano errati i valori multibyte stampati per MAF, iniezione, integratori, minimo e carico. RPM (decodificato direttamente), campi a un byte, pacchetti grezzi e checksum non erano coinvolti.

Corretto il nome in `readBigEndian16`. Aggiunto al test host il contesto con la stessa macro Arduino, cosi da rilevare una regressione che i precedenti test desktop senza macro non coprivano. Le dieci catture sono state rielaborate con il decoder C++ corretto e confrontate con formule indipendenti Python per i campi coinvolti. **Le righe derivate originarie dei campi interessati non sono evidenza valida: usare il risultato corretto.** I log originali restano integri per tracciabilita.

Build corretta SUCCESS, RAM 19532 byte, programma 315553 byte. Test: 16 FTDI, 982 host/mock, 47 DS2 e 61 analogici passati. Firmware corretto caricato con hash esptool verificati; boot su COM5 pronto e tx=0. Non sono state inviate nuove richieste dopo la correzione: i valori corretti di questa sessione provengono dalla rielaborazione offline delle dieci risposte, non da una nuova cattura on-device.

## Comportamento durante questa prova

Nessun polling automatico sulla scheda. Ogni READ_MS42 seguito da Invio richiede esattamente una risposta analogica. Il limite della versione usata era dieci tentativi per connessione, con minimo 1000 ms tra richieste e almeno 300 ms di RX quieto. Solo una risposta positiva decodificabile riabilita il comando; timeout, risposta negativa, checksum/trasporto/layout errati bloccano i successivi fino alla riconnessione. Non ci sono retry o comandi accodati. Il ciclo di questa sessione e stato gestito dal PC e si e fermato a dieci campioni. Una nuova connessione/reset azzera il contatore, ma non avvia alcuna lettura.

Per il comportamento corrente consultare la [specifica DS2](MS42_DS2_PROBE.md) e lo [stato delle verifiche](STATO_E_VERIFICHE.md). Il firmware principale e le altre modalita USB restano separati. La conferma dell'utente su 0 rpm/21 C della prima cattura non si estende automaticamente a tutti i nuovi campi.

## Artefatti

- [Log originale del ciclo](../logs/ms42-extended-ten-reads-2026-11-12.txt).
- [Dieci frame e output originale, inclusi i campi derivati errati](../tests/data/ms42-extended-ten-reads-2026-11-12.json).
- [Risultati corretti e intervalli](../tests/data/ms42-extended-corrected-2026-11-12.json).
- [Upload prima versione estesa](../logs/ms42-extended-upload-2026-11-12.txt).
- [Upload della correzione](../logs/ms42-extended-fixed-upload-2026-11-12.txt).
- [Avvio corretto senza nuovi invii](../logs/ms42-extended-fixed-boot-2026-11-12.txt).
