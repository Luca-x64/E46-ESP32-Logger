# Probe MS42 DS2

Specifiche del probe separato al 12 novembre 2026. [Uso](GUIDA_UTENTE.md), [stato delle verifiche](STATO_E_VERIFICHE.md), [decoder](MS42_ANALOG_DECODING.md). Il probe resta indipendente; il [monitor nel main](MS42_MONITOR.md) riusa trasporto, framing e decoder con un controller distinto.

## Comando e framing

Ambiente `esp32s3-ms42-probe`, macro `USB_PROBE_MS42_DS2=1`, FTDI 9600 8E1. L'unica richiesta diagnostica consentita è:

```text
12 05 0B 03 1F
```

Indirizzo DME `0x12`, lunghezza 5, lettura analogica `0B 03`, XOR finale. Si invia soltanto dopo la riga esatta `READ_MS42` terminata da newline; nessun invio diagnostico al boot, reset o collegamento. Non sono disponibili scritture ECU, attuazioni, cancellazione errori, scansioni o cambio baud.

[ms42_ds2.h](../include/ms42_ds2.h) gestisce la transazione senza dipendenze USB: eco opzionale esatta, indirizzo, lunghezza da 4 a 128 byte e XOR. Nessuna risincronizzazione cercando un frame valido dentro dati corrotti. Timeout transazione 2000 ms, quiete finale 100 ms. Un frame positivo nel parser non implica automaticamente un layout analogico valido.

[ms42_probe.h](../include/ms42_probe.h) adatta console e FTDI: una sola transazione attiva, massimo dieci tentativi per connessione, almeno 1000 ms tra richieste e 300 ms di RX quieto. Solo una risposta positiva decodificabile riabilita il comando. Timeout, risposta negativa o errori di trasporto/checksum/layout bloccano i successivi fino alla riconnessione. Nessun retry o accodamento. Nuova connessione/reset azzera il contatore senza avviare letture.

## Prima lettura reale riuscita - 12 novembre 2026

Richiesta di 5 byte, eco di 5 byte e risposta `12 26 A0 ... XOR` da 38 byte: `tx=5 rx=43`, zero errori. [Frame e rapporto conservati](evidenze/ms42-analog-2026-11-12.json); il log singolo è stato rimosso nel riordino del 13 novembre. Il risultato dimostra una transazione con quella DME nelle condizioni registrate, non compatibilità universale MS42.

La versione iniziale consentiva una sola richiesta per connessione. Il ciclo successivo di dieci comandi espliciti e la correzione del decoder sono nel [rapporto datato](MS42_ANALOG_DECODING.md#dieci-letture-estese--12-novembre-2026); lo stato corrente non va dedotto dai vecchi banner.

## Test e riferimenti

[Test DS2](../tests/ms42_ds2_tests.cpp): eco, framing, checksum, input corrotti, timeout e cattura reale. I test host coprono l'adattatore USB; il decoder analogico ha una suite separata. Esiti aggiornati nello [stato](STATO_E_VERIFICHE.md#verifiche-software-registrate).

Fonti di implementazione: [definizione MS42 ADX](https://github.com/ChrisHolmgaard/ALDLdroid/blob/main/BMW%20MS42%20-%20standard.adx), [bmw-coding ds2.py](https://github.com/oleavr/bmw-coding/blob/master/ds2.py), [handmade0octopus/ds2](https://github.com/handmade0octopus/ds2). Non sostituiscono l'identificazione della ECU o la verifica dei campi sul veicolo.
