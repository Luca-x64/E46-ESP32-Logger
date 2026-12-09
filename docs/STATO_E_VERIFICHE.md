# Stato e verifiche

Aggiornato al 9 dicembre 2026. L’utente ha confermato il funzionamento del progetto prima della pulizia. La revisione ha separato il monitor MS42 via FTDI dal firmware GPIO. Le verifiche successive sono state eseguite su PC, senza caricare una nuova build sulla scheda o ripetere il collaudo su vettura. [Architettura](ARCHITETTURA.md) · [Guida operativa](GUIDA_UTENTE.md)

| Area | Verifica |
|---|---|
| Firmware | Compilati su Windows tutti e tre i target PlatformIO. Verificato che la build Wi-Fi includa i file della dashboard |
| CAN, K-Line e I-bus | Compilato `esp32s3` anche con tutti e tre i bus abilitati. Per il CAN resta da mappare i segnali della vettura |
| PC | Decodificato un frame con `ms42_decode`, generato un report HTML da un viaggio di 914 campioni e verificato STOP con una seriale simulata |
| Web | Verificata la generazione di CSV e HTML fuori dalla scheda |
| OTA | Verificati su PC con SDK simulato i controlli di accesso, il rifiuto a monitor occupato, la gestione dei trasferimenti interrotti, la convalida dell’immagine e i percorsi di conferma e rollback |
| Android | APK da ricompilare. Gradle e Android SDK non erano disponibili nell’ambiente usato per la revisione |

I GPIO del pannello sono nel profilo di build. Il cablaggio dei bus diretti richiede transceiver dedicati. [Cablaggio](APPUNTI_HARDWARE.md#configurazione-del-pannello) · [Percorso GPIO](ARCHITETTURA.md#percorso-gpio-per-can-k-line-e-i-bus) · [Compilazione Android](INSTALLAZIONE_APK.md)

## Stima marcia

Il firmware usa la stima v4 per digit, OLED e Web. La stima viene pubblicata dopo la conferma del rapporto e decade se i dati scadono o il rapporto è ambiguo. Lo storico esteso aiuta a mantenere una marcia già confermata durante l’accelerazione. Il confronto storico fra C++ e Python ha dato gli stessi risultati su 2.049 campioni. Senza annotazioni indipendenti di marcia e frizione, il confronto misura la coerenza fra le due implementazioni. [Parametri della vettura](APPUNTI_HARDWARE.md#ruote-e-rapporti-della-vettura)

## Installazione a bordo

Gli appunti hardware riportano le verifiche di cablaggio, i rapporti della vettura e le questioni ancora aperte sull’alimentazione sottochiave e sullo spegnimento. Le temperature candidate di olio e uscita radiatore richiedono un confronto indipendente prima di usarle come misure di riferimento. [Installazione a bordo](APPUNTI_HARDWARE.md#installazione-a-bordo) · [Conversioni MS42](MS42.md#decoder-analogico)
