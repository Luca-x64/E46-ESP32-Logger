# Stato ed evidenze

Aggiornato al 2 dicembre 2026. Per riprendere il lavoro, parti dalla [guida operativa](GUIDA_UTENTE.md) e usa questa pagina per confrontare codice, build e prove fisiche.

## Firmware effettivamente caricato

L’ultimo caricamento documentato è del **14 novembre 2026**, su COM5, con `esp32s3-ms42-monitor`, stima **v3** e profilo con digit e pulsante. Esptool ha verificato la scrittura. Il controllo successivo ha mostrato una console attiva e FTDI scollegato, con zero richieste e campioni. [Console di upload e hash](evidenze/ms42-upload-2026-11-14.txt)

Il codice corrente contiene **v4**, monitor Wi-Fi, OLED, digit e pulsante configurabili e demo da banco. Nel profilo di lavoro i GPIO del pannello sono non assegnati. Il 2 dicembre il PC rilevava soltanto porte Bluetooth. L’upload delle build successive resta aperto. [Configurazione del pannello](GUIDA_UTENTE.md#configurare-pulsante-oled-e-display-a-sette-segmenti)

<a id="revisione-del-progetto-e-configurazione-del-pannello-2-dicembre"></a>

## Verifiche software registrate

| Area | Ultimo riscontro utile |
|---|---|
| Firmware e pannello | Su Windows sono passate 10 suite CTest. Il target legacy, i due monitor MS42 e la demo del pannello compilano con GPIO non assegnati. Wi-Fi e demo OLED/digit compilano anche con un profilo temporaneo con tutte le periferiche abilitate. I test coprono rotazione, scadenza, conflitti, pulsante e I²C simulato |
| Web e memoria flash | Anteprima browser con catture reali. Cursori, STOP, recupero archivio, file troncati e rotazione provati in simulazione. Resta la prova con USB Host e Wi-Fi attivi sulla scheda |
| PC | Test Windows su sorgenti e replay. Suite POSIX reale saltata su Windows. La guida conserva l’avvio Linux per il collaudo sul sistema effettivo |
| Android | Sorgenti e test unitari presenti. APK e prove sul telefono da eseguire. JDK, Gradle e SDK Android mancavano nell’ambiente usato per il controllo e il download era inaccessibile. [Procedura di build e installazione](INSTALLAZIONE_APK.md) |

## Prove fisiche conservate

| Data | Prova | Riscontro |
|---|---|---|
| 12 nov | Prima lettura DS2 | Frame A0 da 38 byte, 5 TX e 43 RX con eco. [Frame](evidenze/ms42-analog-2026-11-12.json) |
| 12 nov | Monitor al minimo | 60 risposte valide in un minuto con LIVE esplicito, zero errori e STOP confermato. [Log](../logs/reference/ms42-realtime-20261112-231719.txt) · [Validazione](evidenze/ms42-realtime-20261112-231719-validation.json) |
| 12 nov | STOP pendente e budget | Una richiesta in volo si completa dopo STOP. Il successivo START usa i tentativi rimasti del budget di dieci. [Rapporto](evidenze/ms42-monitor-robustness-20261112-230334.json) |
| 12 nov | Riconnessione USB a riposo | Un ciclo fisico di distacco e ripristino FTDI. La console torna a READY senza riavviare le letture sul firmware monitor di quel giorno. [Rapporto](evidenze/ms42-monitor-hotplug-20261112-225638.json) |
| 13 nov | Digit e pulsante | L’utente ha confermato cifre 0–9 e trattino nella demo, poi cambio pagina dal pulsante. [Digit](evidenze/5161bs-demo-2026-11-13.json) · [Pulsante](evidenze/ms42-pulsante-pagine-2026-11-13.json) |

Le prove usano versioni e condizioni registrate nei rapporti. Le catture verificano il trasporto e la coerenza del decoder. Le misure fisiche richiedono un confronto indipendente. I log originali sono in [logs/reference](../logs/reference/) e le evidenze in [docs/evidenze](evidenze/).

## Stima marcia

La v4 è identica in C++ e Python sui 2049 campioni di replay. Il calcolo richiede conferma del rapporto e invalida la stima su scadenza o ambiguità. Lo storico esteso serve a mantenere una marcia già confermata durante l’accelerazione. I limiti sono nel [codice](../scripts/ms42_gear.py) e i parametri della vettura negli [appunti hardware](APPUNTI_HARDWARE.md#ruote-e-rapporti-della-vettura).

| Cattura | Campioni | Stima disponibile v3 → v4 |
|---|---:|---:|
| 13 novembre | 928 | 602 → 616 |
| 14 novembre, primo viaggio | 207 | 125 → 128 |
| 14 novembre, secondo viaggio | 914 | 472 → 478 |

Sono conteggi di disponibilità. Le marce e lo stato della frizione non erano annotati in modo indipendente. Resta una prova su strada annotata. I [report HTML](../logs/charts/) e il [risultato del replay](evidenze/ms42-marce-strada-2026-11-14.json) conservano il dettaglio.

Dopo la build host, ripeti il replay v3/v4. Lo script usa come base il commit locale `9cb9a42`. Con altri sistemi indica il binario `display_ui_tests` generato da CMake.

```powershell
.\.tools\venv\Scripts\python.exe scripts/ms42_gear_replay.py --cpp build/host-msvc/display_ui_tests.exe
```

## Prossimi passi

1. **Pannello:** assegna pin e comune reali, prova i tre componenti insieme con la demo, poi carica il monitor desiderato.
2. **USB e viaggi:** verifica USB Host e Wi-Fi insieme per un viaggio prolungato e recupera l’archivio dopo un riavvio. Definisci alimentazione sottochiave e comportamento allo spegnimento prima dell’installazione.
3. **Android:** produci un APK verificato. Prova collegamento, ripresa trasferimenti, copie locali, consultazione ed esportazione offline e condivisione dei log. Per gestire più monitor o un reset dell’archivio, identifica i viaggi con un’identità persistente dell’archivio oltre all’ID locale.
4. **Dati:** verifica la stima marcia v4 e confronta olio candidato e uscita radiatore con una fonte indipendente.

Il percorso attuale usa solo il blocco analogico MS42. Retro e folle richiedono un segnale indipendente. Pressostato e pressione olio restano fuori dal lavoro corrente. Il controllo dal volante e l’acquisizione CAN/I-bus richiedono una scelta e prove dedicate.
