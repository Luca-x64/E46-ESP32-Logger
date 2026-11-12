# Handoff E46-ESP32

Aggiornamento documentale: 11 novembre 2026. Il progetto era chiamato MS42; i percorsi del vecchio PC nei log sono storici. Le precedenti istruzioni AGENTS.md sono state revocate dall'utente; questo documento orienta sullo stato attuale senza ripristinarle.

## Documenti di riferimento

| Per sapere… | Leggere |
|---|---|
| Cosa è implementato e quali prove sono state fatte | [Stato ed evidenze](STATO_E_VERIFICHE.md) |
| Come funzionano main.cpp, KLine.h e CarCore.h | [Architettura](ARCHITETTURA.md) |
| Come compilare, usare la console e preparare nuove prove | [Guida utente](GUIDA_UTENTE.md) |
| Quali PID e fonti K-line/DS2 sono disponibili | [TLDR](../quick_read_TLDR.md) |
| Cosa sviluppare e in quale ordine | [Roadmap](../ROADMAP.md) |
| Quali appunti elettrici rimangono da verificare | [Appunti hardware](APPUNTI_HARDWARE.md) |
| Da dove provengono le decisioni | [LAST_CHAT storico](../LAST_CHAT.md) e [archivio](../archivio/README.md) |

## Punto di ripartenza

Aggiornamento successivo al riordino: strumenti Windows installati dall'utente; build `esp32s3-usb-probe` e upload esptool su COM5 riusciti. La scheda esegue ora il probe USB, con stack avviato e memoria corretta, ma **nessuna periferica enumerata**: `devices=0` con chiavetta USB-C indicata dall'utente. Ripartire dal confronto della chiavetta sul PC e dalla verifica del percorso OTG; vedere [prova e log](PROVA_USB_OTG.md). Non dichiarare già verificati porta dati, alimentazione, FTDI o auto. Il sorgente principale e CarCore restano invariati; il ripristino del firmware principale è descritto nella prova.

Il prossimo risultato atteso è il trasporto USB-OTG Host FTDI verso il cavo BMW, con console separata UART0/QinHeng. `EspKWire` è tuttora un adattatore UART/GPIO; abilitare `CAR_ENABLE_KLINE` non aggiunge il trasporto USB. La console e il profilo memoria sono già stati corretti: la diagnosi di console muta del vecchio contesto è superata da LAST_CHAT.

I dati vettura sono dichiarazioni del progetto; le prove console/flash/PSRAM sono riportate dalla sessione precedente; la compatibilità diagnostica MS42 rimane da dimostrare. Non esiste ancora una cattura della vettura usata dai test host. Le regole cruise/tasti e la tabella CAN sono vuote.

La roadmap conserva le decisioni dell'utente: I-bus successivo RX-only, CAN fuori MVP, pagine ridotte, cruise abilitato anche in standby bloccante, indicatore marcia futuro e LED opzionali. La sospensione delle richieste di pagina è ancora una proposta. Questi punti descrivono requisiti e limiti correnti, non funzionalità completate.

Per nuove verifiche registrare separatamente data, comando, ambiente, esito e limiti di test host, build target e prova hardware. Nel riordino sono stati controllati solo documenti, collegamenti e integrità dei file preservati.
