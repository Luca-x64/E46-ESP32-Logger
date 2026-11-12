# Backend USB Host FT232R

Contratto tecnico al 12 novembre 2026. [Stato e prove](STATO_E_VERIFICHE.md), [uso e build](GUIDA_UTENTE.md). Il trasporto resta un componente separato dalla diagnostica; è usato dai probe e dal nuovo [monitor nel main](MS42_MONITOR.md).

## Componenti e configurazione

[ftdi_protocol.h](../include/ftdi_protocol.h) contiene configurazione, parser descrittori e rimozione degli stati, testabili senza Arduino. [ftdi_host.h](../include/ftdi_host.h) gestisce il client USB asincrono; [usb_host_runtime.h](../include/usb_host_runtime.h) condivide il ciclo USB fra main e probe; [usb_host_probe.cpp](../src/usb_host_probe.cpp) seleziona la modalità di prova e produce la console.

Selezione `0403:6001`, `bcdDevice=0600`, interfaccia vendor alternate 0 e due endpoint bulk da 64 byte letti dai descrittori. Altre periferiche restano in enumerazione. Non sono implementati hub o più dispositivi FTDI simultanei.

Sequenza: reset, formato seriale senza break, 9600 baud (divisore 312,5, valore `0x4138`), flow control disabilitato, DTR/RTS deasserted, event/error characters disabilitati, latency timer 16 ms, purge RX/TX. READY arriva solo dopo il completamento dei controlli. Default 8N1; il parametro `evenParity` abilita 8E1 (`SET_DATA=0x0208`) nel probe MS42. Questo non implementa slow init o altri protocolli diagnostici.

## Bulk e stato

- IN continuamente riarmato; eliminazione di due byte di stato **per ogni pacchetto USB**, anche quando contiene solo stati. Contatori modem/linea, errori UART, malformed e overflow della coda RX da 512 byte.
- `write(data,n)` accetta al massimo 64 byte, li copia internamente e applica backpressure fino al completamento. Nessun prefisso FTDI nel payload OUT. Il ritorno indica accettazione; `txBytes` indica completamento USB, non prova della ricezione fisica sul filo.
- Nessun retry automatico delle scritture fallite. Il solo probe FTDI non chiama `write` né espone TX dalla console; il probe MS42 aggiunge il proprio comando consentito.

## Errori e riconnessione

Un solo proprietario gestisce stato e callback nel loop/client events. Su DEV_GONE si fermano nuove submission, si eseguono halt/flush dei bulk e si attendono le callback prima di liberare buffer, rilasciare interfaccia e chiudere device. La riconnessione ripete tutta la configurazione. `begin` rifiuta handle nullo o riapertura prima del rilascio; l'oggetto non è copiabile o spostabile.

Errori transfer/submit bloccano il trasporto fino allo scollegamento. Watchdog dei controlli dopo 3 secondi: segnala l'errore ma conserva il buffer ancora in volo. IDF 4.4 non offre timeout transfer; non viene simulata una callback né liberata memoria posseduta dallo stack. Recupero automatico STALL non implementato.

## Parametro sola enumerazione

`USB_PROBE_ENUMERATION_ONLY=1` esclude l'intero backend FTDI: nessuna istanza, claim interfaccia, richiesta vendor, configurazione seriale o bulk applicativo. Il valore 0 mantiene il trasporto; valori diversi da 0/1 sono rifiutati. Il parametro è incompatibile con `USB_PROBE_MS42_DS2=1`.

Ambiente dedicato `esp32s3-usb-enumeration`; serve build e upload, non un comando runtime. Restano reset bus e richieste standard USB: la modalità non certifica l'alimentazione o il cablaggio del cavo.

## Copertura e limiti

I [test protocollo](../tests/ftdi_tests.cpp) coprono configurazione, descrittori, pacchetti multipli e stati/errori. I [test host/mock](../tests/ftdi_host_tests.cpp) esercitano copia OUT, backpressure, IN, overflow, rimozione con trasferimenti in volo, callback ritardate, errori e allocazioni parziali. Verificano l'ownership, non il controller o i tempi elettrici.

L'hardware ha dimostrato configurazione, stati, un hotplug e payload diagnostici reali; non misura indipendentemente il baud né prova ogni condizione di distacco. Il vecchio esito “solo stati, nessun payload verificato” è superato dalle letture DS2 registrate nello [stato corrente](STATO_E_VERIFICHE.md).

Fonti: [driver Linux FTDI](https://github.com/torvalds/linux/blob/master/drivers/usb/serial/ftdi_sio.h), [divisori FTDI](https://ftdichip.com/Support/Knowledgebase/aliasingbaudrates.htm), header dell'IDF installato nel progetto. Riferimenti di implementazione, non collaudi del cavo.
