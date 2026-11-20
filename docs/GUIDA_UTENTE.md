# Guida utente

Per sapere cosa è caricato e verificato consultare [stato ed evidenze](STATO_E_VERIFICHE.md). I comandi seguenti sono istruzioni riproducibili, non operazioni eseguite dal riordino.

## Scegliere la modalità

| Ambiente PlatformIO | Funzione | Invii diagnostici |
|---|---|---|
| `esp32s3-usb-enumeration` | Enumerazione e connessioni USB; FTDI escluso | Nessuno; restano le operazioni USB standard |
| `esp32s3-usb-probe` | Configurazione FTDI 9600 8N1, ricezione bulk/stati | Nessuno: nessun comando TX esposto |
| `esp32s3-ms42-probe` | FTDI 9600 8E1 e comando analogico MS42 | Una richiesta per comando esplicito |
| `esp32s3-ms42-monitor` | Main con FTDI/DS2, Store e monitor compatto | READ, ciclo limitato START o continuo LIVE espliciti |
| `esp32s3-digit-demo` | Ciclo sintetico 0–9 e `-` sul 5161BS, ogni 1,5 s; pulsante ignorato | Nessuno: USB Host e protocolli veicolo assenti |
| `esp32s3` | Main predefinito e console pagine precedenti | Bus GPIO e USB DS2 disabilitati |

Modalità alternative: richiedono compilazione e upload, non sono commutabili dalla console. Leggere il banner della scheda per identificare quella attiva.

## Compilazione e upload Windows

Dalla cartella progetto, lo [script](../scripts/usb-host-probe.ps1) usa `.tools/venv`, cache `.platformio-windows` e build `.pio-windows/build`, separate dai pacchetti Linux precedenti. Senza `-Upload` compila soltanto:

```powershell
.\scripts\usb-host-probe.ps1 -EnumerationOnly
.\scripts\usb-host-probe.ps1
.\scripts\usb-host-probe.ps1 -Ms42Read
.\scripts\usb-host-probe.ps1 -Ms42Monitor
.\scripts\usb-host-probe.ps1 -DigitDemo
```

Per caricare aggiungere `-Upload -Port COM5`. `-RestoreMain` seleziona il main predefinito. Le opzioni `-RestoreMain`, `-EnumerationOnly`, `-Ms42Read`, `-Ms42Monitor` e `-DigitDemo` sono mutuamente esclusive. Chiudere i monitor che occupano COM5 prima dell'upload. COM5 è la porta osservata nella sessione, non un identificativo universale. La demo sostituisce temporaneamente il monitor MS42: per ripristinarlo caricare con `-Ms42Monitor -Upload -Port COM5`.

## App Android E46 Monitor

Il progetto Kotlin e Jetpack Compose è in `android/` e richiede Android 10 o successivo sul telefono. Per la build usare JDK 17, Gradle 8.9 e Android SDK 35.

```powershell
gradle -p android :app:assembleDebug :app:testDebugUnitTest
```

L’APK di debug viene scritto in `android/app/build/outputs/apk/debug/app-debug.apk`. In **Impostazioni** inserire la password mostrata dalla console del firmware Wi-Fi e autorizzare la rete **E46-Monitor**. Alle aperture successive l’app richiede la rete salvata. **Stato** mostra le quattro verifiche e i comandi di recupero. Scorrere a destra o a sinistra per cambiare preset e usare **Modifica** per cambiare le misure.

Il firmware `esp32s3-ms42-wifi` acquisisce automaticamente appena il cavo è pronto. **Stop** nel browser mette in pausa l’acquisizione fino ad **Avvia**, **Riprova collegamento** o al successivo avvio del monitor. Da **Viaggi** si possono consultare ed esportare offline le sessioni sincronizzate. La cartella scelta in **Impostazioni** riceve copie JSONL verificate. **Diagnostica** è disponibile anche offline da **Stato** e **Impostazioni**.

## Avvio su Linux / EndeavourOS

Il monitor supporta terminali Windows e Linux: L/S/Q, N/Spazio e Ctrl+C funzionano senza premere Invio. Su Linux viene ripristinata la configurazione del terminale all'uscita. Usare un terminale abbastanza grande per il riepilogo (circa 110 colonne e 45 righe).

Su EndeavourOS / Arch installare Python e pySerial:

```bash
sudo pacman -Syu --needed python python-pyserial
python3 -m serial.tools.list_ports -v
```

Dalla cartella del progetto:

```bash
bash Apri-monitor-MS42.sh --demo --once
bash Apri-monitor-MS42.sh --list-ports
bash Apri-monitor-MS42.sh --port /dev/ttyACM0
```

Sostituire `/dev/ttyACM0` con la porta del bridge USB-UART dell'ESP32 elencata sul proprio PC (può essere `/dev/ttyUSB0` o un percorso stabile sotto `/dev/serial/by-id/`). La porta va indicata esplicitamente su Linux. Il launcher trova i file anche se avviato da un'altra cartella; `PYTHON` permette di scegliere un interprete diverso. Non collega direttamente il PC al cavo FTDI della vettura: resta il monitor dell'ESP32. L'apertura è passiva, L avvia le letture e Q/Ctrl+C invia STOP, chiude la seriale e genera il report.

Se la porta segnala permessi insufficienti, controllare `ls -l /dev/ttyACM0`. Su Arch il gruppo tipico è `uucp`; se è quello indicato, aggiungere il proprio utente e uscire/rientrare nella sessione desktop:

```bash
sudo usermod -aG uucp "$USER"
```

Riferimenti: [pacchetto pySerial Arch](https://archlinux.org/packages/extra/any/python-pyserial/), [permessi seriali e regole udev PlatformIO](https://docs.platformio.org/en/stable/core/installation/udev-rules.html).

Per compilare anche il firmware su Linux, usare un ambiente separato da quello Windows:

```bash
sudo pacman -Syu --needed python-pip
python3 -m venv .tools/venv-linux
.tools/venv-linux/bin/python -m pip install platformio
.tools/venv-linux/bin/pio run -e esp32s3-ms42-monitor
```

Per l'upload, chiudere il monitor e aggiungere `-t upload --upload-port /dev/ttyACM0` al comando `pio run`. Per i test host installare `base-devel cmake`, quindi usare i comandi CMake della sezione test. Le build e gli strumenti restano nelle cartelle locali già escluse da Git.

## Console dei probe

Porta COM, 115200 baud. `u` richiede lo stato; controllare modalità, `devices`, `opened`, VID/PID e, quando attivo, `FTDI_STATUS ready`. In enumerazione deve comparire:

```text
USB_MODE enumeration_only=1 ftdi_vendor_requests=disabled serial_bulk=disabled
```

La sola enumerazione osserva USB senza leggere la DME. Se compare `devices=0`, non tentare richieste: nelle prove precedenti un riavvio completo ha ripristinato il collegamento, ma la causa non è stata identificata.

Nel probe MS42, dopo aver concordato le condizioni della prova, inviare la riga esatta `READ_MS42` seguita da Invio. Una riga produce una richiesta `12 05 0B 03 1F`; nessun polling o retry automatico. Massimo dieci tentativi per connessione, almeno 1000 ms tra richieste e 300 ms di RX quieto. Attendere una risposta positiva decodificabile prima di un nuovo comando; errori o timeout bloccano fino alla riconnessione. Non automatizzare un reset per aggirare il blocco. Vedere [specifica DS2](MS42_DS2_PROBE.md).

Conservare frame grezzo, output, contatori, firmware e condizioni della prova. Un checksum corretto non valida automaticamente le misure interpretate.

## Monitor MS42 nel main

Compilare con `-Ms42Monitor`; aggiungere `-Upload -Port COM5` per caricare. La console usa 115200 baud e comandi seguiti da Invio:

| Comando | Effetto |
|---|---|
| `STATUS_MS42` | Mostra stato e contatori senza interrogare l'auto |
| `READ_MS42` | Una lettura del blocco analogico già consentito |
| `START_MS42` | Avvia fino a dieci tentativi totali per connessione, almeno un secondo fra invii |
| `LIVE_MS42` | Letture continue, almeno un secondo fra invii, fino a STOP o errore/disconnessione |
| `STOP_MS42` | Ferma gli invii successivi; una richiesta già in volo viene conclusa |

Attendere `ready=yes`. Un comando troppo precoce o in errore è rifiutato, senza accodamento. STOP/START non rinnova il budget. LIVE è una scelta esplicita che permette di proseguire oltre dieci tentativi, senza azzerare il contatore. Dopo errore o riconnessione non riparte automaticamente. La nuova build gestisce pagine configurabili: `n` seguito da Invio avanza, `p` non torna indietro. `data=stale` indica più di tre secondi dall'ultimo campione; `disconnected_or_error` invalida il dato immediatamente. Dettagli e limiti nella [specifica monitor](MS42_MONITOR.md).

Per registrare una prova realtime di 60 secondi e inviare STOP al termine, dopo aver verificato le condizioni dell’auto:

```powershell
.\.tools\venv\Scripts\python.exe .\scripts\ms42_live_capture.py --port COM5 --seconds 60
```

Lo script usa lo stesso formato della dashboard e salva una sessione in `logs/realtime/`; avvia LIVE esplicitamente dopo il controllo dello stato iniziale. Ctrl+C tenta STOP e ne osserva l’esito. Chiudere semplicemente una console seriale non ferma il firmware: inviare `STOP_MS42` prima di terminarla.

## Terminale compatto sul PC

Aprire [Apri-monitor-MS42.cmd](../Apri-monitor-MS42.cmd) con doppio clic, oppure dalla cartella del progetto:

```powershell
.\.tools\venv\Scripts\python.exe .\scripts\ms42_dashboard.py --port COM5
```

Mostra giri, velocità, temperatura acqua, **temperatura olio non validata**, aria aspirata, tensione ECU, portata aria MAF e correttori STFT delle due bancate. Mostra anche i contatori USB, la cartella della sessione e il numero di campioni salvati. Aria, tensione, MAF e STFT sono già nelle righe console del firmware del 12 novembre: mostrarli non aggiunge richieste ECU e non modifica il campionamento, circa una volta al secondo.

L'olio usa il campo ADX già decodificato, emesso dalla nuova build monitor come `oil_candidate_c`. La dashboard mantiene `--` se il firmware non lo invia o se il campione è scaduto. Per riceverlo live nella schermata serve caricare la build aggiornata `esp32s3-ms42-monitor`; il firmware del 12 novembre non emette quel campo compatto. Il registro CSV può invece ricavarlo dal frame grezzo anche con quel firmware. La formula non è ancora verificata con una misura indipendente sulla vettura.

- **L**: avvia letture continue, dopo aver verificato collegamento e condizioni della vettura.
- **N** oppure **Spazio**: pagina successiva; dopo l'ultima torna alla prima. Nessun comando diagnostico.
- **S**: invia STOP.
- **Q** oppure **Ctrl+C**: invia STOP, attende conferma e chiude la COM.

L'apertura è passiva: non avvia letture né resetta volontariamente la scheda. Chiudere prima altri programmi che usano COM5. Dati scaduti, perdita console o disconnessione diventano `--`, non zero. Uscire con Q e controllare `STOP confermato`; chiusura forzata della finestra o perdita della COM non garantiscono l'invio di STOP.

Anteprima senza collegamento all'auto:

```powershell
.\.tools\venv\Scripts\python.exe .\scripts\ms42_dashboard.py --demo --once
```

Le verifiche comprendono replay della cattura reale, scadenza, disconnessione, conferma STOP e registrazione con seriale simulata. Esiti nello [stato corrente](STATO_E_VERIFICHE.md#verifiche-software-registrate). La prova su strada del 13 novembre ha registrato 928 frame validi; l'utente conferma il funzionamento delle pagine e del pulsante. La marcia ha richiesto una correzione, verificata per ora offline; la demo usa il primo campione registrato, con olio 38,77 °C secondo il decoder.

## Indicatore della marcia stimata

La dashboard mostra **Marcia stimata: 1–5 oppure `--`**. Con il protocollo attuale mostra la marcia calcolata dall'ESP32, uguale al digit; il calcolo locale resta per demo, vecchi firmware e CSV. **La correzione v3 della marcia risulta caricata il 14 novembre; il nuovo comportamento di digit e CMD resta da verificare con una prova annotata sulla vettura.** I parametri della vettura sono raccolti in [ms42_gear.py](../scripts/ms42_gear.py): diametro 634,3 mm (225/45 R17), differenziale 3,45 e rapporti nominali Getrag S5D 250G 4,23 / 2,52 / 1,66 / 1,22 / 1,00. Il cambio della 320i 2.0 da 150 CV è stato confermato dall'utente; gli arrotondamenti originali della foto restano negli appunti hardware. Il diametro da 16″, 631,9 mm, resta conservato come alternativa.

Il rapporto osservato è `rpm × 60 × π × diametro_mm / (velocità_kmh × differenziale × 1 000 000)`. La versione `acceleration_interval_v2` confronta la velocità teorica di ogni marcia con quella ricevuta, con margine `6% × velocità + 1 km/h` per la risoluzione intera del dato. Durante accelerazioni moderate considera anche i giri del campione precedente: distanza 0,5–1,5 s, aumento RPM massimo 20%, velocità non diminuita di oltre 1 km/h. L'intervallo rappresenta un possibile ritardo della velocità, non una latenza ECU misurata; non estrapola la velocità né modifica i rapporti. Se l'intervallo è compatibile con più marce il risultato resta sconosciuto. Una sola marcia candidata deve comparire in due campioni distinti. Le ripetizioni della stessa lettura non contano. Fra i campioni devono trascorrere 0,5–2,5 secondi; interruzioni, riavvii del tempo MCU e riconnessioni richiedono una nuova conferma.

La versione `tracking_hysteresis_v3` aggiunge stabilità alla logica v2 descritta sopra. Una marcia già confermata può restare visibile entro un margine di mantenimento `10% × velocità + 1 km/h`, verificando che nessun altro rapporto sia compatibile con la fascia allargata. Questa fascia non permette di acquisire una nuova marcia. Dopo un solo campione senza corrispondenza, lasciato vuoto, lo stesso rapporto può essere recuperato subito se torna compatibile entro 2,5 s dall'ultima conferma. Due vuoti, dati invalidi, scadenza, ambiguità o un diverso rapporto candidato annullano la memoria. Le ripetizioni dello stesso campione non consumano né rinnovano questa finestra.

Il codice attuale `acceleration_tracking_v4` recupera alcuni vuoti in accelerazione usando fino a due campioni precedenti, solo per una marcia già confermata, con crescita RPM/velocità e limiti temporali e di incremento. L'intervallo deve restare compatibile con un solo rapporto. Non acquisisce nuove marce con la finestra estesa e rifiuta acquisizioni ambigue durante aumenti RPM rapidi. [Regole, confronto sui due viaggi e limiti](STATO_E_VERIFICHE.md#correzione-v4-delle-perdite-in-accelerazione-14-novembre-non-caricata). **La v4 non è ancora caricata sull'ESP32: digit e dashboard live mostrano la v3 della scheda, mentre i nuovi CSV del PC vengono calcolati con v4.** Serve l'upload per allineare la stima MCU, poi una prova annotata su strada.

Sotto 5 km/h o 600 rpm, con valori mancanti/invalidi, dati scaduti o rapporto non compatibile compare `--`. Quando cambia il rapporto candidato, la vecchia marcia viene nascosta fino alla conferma della nuova. A circa 1 Hz questa stabilizzazione introduce un ritardo: non misura il tempo meccanico di cambiata. Il margine di mantenimento può ritardare la scomparsa quando si preme la frizione; serve un nuovo collaudo su strada, non basta contare le assegnazioni recuperate nel replay.

La vecchia versione è stata provata su strada con interruzioni sotto accelerazione; la **correzione è verificata solo offline**, caricata il 14 novembre e da collaudare con una prova annotata sulla vettura. Ruote sotto carico, rapporti arrotondati, slittamento e precisione della velocità possono alterarla. Folle, frizione e retromarcia non sono riconoscibili con certezza: possono anche produrre temporaneamente un rapporto compatibile con una marcia avanti. Non vengono quindi visualizzate sigle N/R come se fossero misure.

La schermata CMD non mostra più la misura delle ruote; il parametro rimane nel calcolo e nei metadati del log. Il rapporto nominale documentato della retro del Getrag S5D 250G è 4,04:1: con i dati attuali può essere confusa con la prima. Per il futuro display a una cifra, R richiede un segnale indipendente valido di retro inserita. [Fonti, limiti e proposta](APPUNTI_HARDWARE.md#retromarcia-e-display-a-una-cifra).

Anteprima simulata della terza a 2000 rpm, senza COM e senza creare log (scegliere 1–5):

```powershell
.\.tools\venv\Scripts\python.exe scripts/ms42_dashboard.py --demo --demo-gear 3 --once
```

Nei nuovi CSV, `gear_estimated` contiene 1–5 o una cella vuota; `gear_reason` distingue `estimated`, `tracking` (mantenimento nella fascia allargata), `tracking_acceleration` (recupero con storico di accelerazione v4), `reacquired` (recupero dopo un solo vuoto), `stabilizing`, `low_speed_or_rpm`, `ratio_mismatch`, `ambiguous` e `invalid_data`. Il registratore usa frame validati e timestamp MCU, con la stessa finestra temporale limitata dell'algoritmo firmware. `session.json`, schema 2, conserva geometria, rapporti, soglie e versione dell'algoritmo. Il CSV ricalcola offline, mentre il CMD usa il valore MCU. Possono differire se PC e firmware hanno versioni diverse (come nelle catture antecedenti all'upload del 14 novembre), oppure perdono aggiornamenti diversi; i vecchi log restano immutati.

## Pagine configurabili e pulsante

**Stato attuale:** monitor MS42 con digit integrato e **pulsante abilitato su GPIO4/GND** (`button.gpio=4`, pull-up interno, debounce 35 ms). Aprire `Apri-monitor-MS42.cmd`: nella stessa finestra si vedono un **riepilogo generale fisso** e una **pagina selezionata** dal pulsante. Il launcher prova a impostare 110 colonne e 45 righe per visualizzare entrambi. N/Spazio equivalgono a una pressione; si avanza soltanto e dopo la quarta pagina si torna alla prima. La pressione lunga non ripete e non torna indietro.

Il riepilogo comprende tutti i **22 valori numerici già decodificati dal blocco analogico**, più marcia e due segnaposto LTFT. Oltre alle misure precedenti mostra radiatore candidato, pedale, farfalla, anticipo, iniezione, carico mg/ciclo, due valori del minimo, quattro duty-cycle riscaldatori lambda e byte ventola grezzo. Nessuna nuova richiesta ECU: il firmware pubblica i campi dello snapshot esistente in ulteriori righe `MS42_DATA`. Olio/radiatore mantengono la nota non validata, LTFT rimane indisponibile; i riscaldatori non sono correzioni carburazione. Il riepilogo resta identico cambiando pagina, ma continua ad aggiornare le misure. Dati scaduti o persi diventano `--` in entrambe le sezioni.

Con FTDI pronto, **L** avvia l'acquisizione; S la ferma, Q invia STOP ed esce. Il digit mostra 1–5 o `-`, il CMD riproduce la stessa stima ricevuta dall'ESP32 (oppure `--`). Nessun avvio automatico e nessuna lettura attivata dal pulsante. Il cablaggio effettivo è negli [appunti hardware](APPUNTI_HARDWARE.md#pulsante-e-digit-5161bs).

La configurazione comune a PC e firmware è [config/display.json](../config/display.json). Le pagine predefinite sono:

| Pagina | Valori |
|---|---|
| `temperature` | Olio (non validato), acqua motore, acqua uscita radiatore (non validata), aria aspirata |
| `olio_marcia` | Olio (non validato), marcia stimata; pagina temporanea modificabile |
| `carburazione` | STFT B1, LTFT B1, STFT B2, LTFT B2, in due colonne |
| `alimentazione` | Tensione ECU, MAF, aria aspirata |

**LTFT B1/B2 sono segnaposto `--`, non misure:** il blocco MS42 attuale fornisce soltanto STFT B1/B2. Non confondere i quattro duty-cycle dei riscaldatori lambda con correzioni carburazione. Nessun nuovo comando ECU è stato aggiunto. La testata CMD mantiene giri e velocità per contestualizzare la marcia; i log salvano tutti i valori ricevuti indipendentemente dalla pagina.

Un clic sul pulsante GPIO4/GND avanza di una pagina, con antirimbalzo 35 ms. Tenerlo premuto non ripete e non torna indietro. Un pulsante premuto all'avvio deve prima essere rilasciato. L'indice resta sull'ESP32 e viene trasmesso periodicamente con `UI_STATE`: il CMD si riallinea anche se aperto dopo una pressione. Riavviare l'ESP32 torna alla prima pagina; riconnettere il solo FTDI conserva la pagina e invalida le misure. Il pulsante non avvia né ferma acquisizioni.

Nel JSON si possono riordinare gli oggetti `pages`, cambiare `title`, i campi nell'array `fields` e il layout `rows`/`grid`. I campi ammessi sono nel catalogo `FIELDS` di `scripts/display_config.py`; sono validati prima di aprire COM o compilare. Il pulsante si disabilita con `button.gpio: -1`, il digit con `gear_digit.enabled: false`. Pin riservati, duplicati e configurazioni incomplete del digit vengono rifiutati. Non modificare il file generato `include/display_config_generated.h`.

Per spostare una pagina dalla riga di comando (posizioni da 1):

```powershell
.\.tools\venv\Scripts\python.exe scripts/display_config.py --move-page olio_marcia 1
```

**Le modifiche al JSON richiedono riavvio della dashboard e ricompilazione/upload del monitor per sincronizzare la scheda.** PlatformIO genera il profilo C++ automaticamente. Se le configurazioni differiscono, il CMD segnala il problema e non invia la navigazione. Con il vecchio firmware, N/Spazio sfogliano solo le pagine locali: pulsante e digit richiedono la nuova build. Il monitor integrato risulta ora caricato e controllato a riposo; dettagli nello stato corrente.

Anteprime indipendenti dall'auto e dal cablaggio:

```powershell
.\.tools\venv\Scripts\python.exe scripts/ms42_dashboard.py --demo --demo-gear 3 --page olio_marcia --once
.\.tools\venv\Scripts\python.exe scripts/ms42_dashboard.py --demo --page carburazione --once
.\.tools\venv\Scripts\python.exe scripts/ms42_dashboard.py --demo --page temperature --once --output json
```

`--pages percorso.json` seleziona una configurazione alternativa per il PC; la build standard usa `config/display.json`. Senza `--once`, la demo interattiva accetta N/Spazio. `--output json` esporta il modello di una pagina nell'anteprima, senza codici terminale.

Il livello di presentazione è separato: sul PC `page_view` produce celle con valore, unità, precisione e qualifiche, mentre `ConsolePageRenderer`/`JsonPageRenderer` decidono come mostrarle. Sul firmware `DisplayUi::Model::view()` produce `PageView`; un futuro display OLED/TFT implementerà `DisplayUi::Renderer::present()` e verrà collegato con `Ms42App::setPageRenderer()`. Il driver dello schermo specifico non è ancora incluso: non è sufficiente collegare un qualsiasi display senza sceglierlo e configurarlo.

Il **5161BS** ha invece già il driver GPIO: mostra 1–5 o `-`, indipendentemente dalla pagina selezionata e dal rendering PC. Stima locale sull'ESP32, due campioni coerenti, stessi rapporti della dashboard; dati scaduti/disconnessione azzerano la conferma e mostrano `-`. Non indica folle o retro. Serve comunque acquisizione READ/START/LIVE esplicita: non sono stati aggiunti avvii automatici. [Cablaggio e resistenze](APPUNTI_HARDWARE.md#pulsante-e-digit-5161bs).

## Dashboard Wi-Fi e viaggi sulla scheda

Compilare il target `esp32s3-ms42-wifi` e caricarlo con la normale procedura PlatformIO del progetto. Su Windows, con l'ambiente locale installato:

```powershell
.\.tools\venv\Scripts\pio.exe run -e esp32s3-ms42-wifi
```

Dopo il caricamento leggere `MS42_WIFI ssid=… password=…` dalla console UART a 115200 baud. La scheda genera la password al primo avvio e la conserva in NVS. Collegare il telefono a **E46-Monitor** e aprire **http://192.168.4.1**. Se il telefono segnala assenza di Internet, scegliere di restare connessi a quella rete.

Con il cavo FTDI pronto, il firmware avvia l'acquisizione e apre un viaggio al primo frame valido. **Stop** lascia terminare l'eventuale richiesta ECU già inviata e chiude il viaggio. **Avvia** riprende l'acquisizione. Se il collegamento alla vettura si interrompe durante l'acquisizione, il monitor tenta il recupero automatico. **Riprova collegamento** e **Riavvia monitor** restano disponibili dal browser. Il telefono può scollegarsi durante la registrazione. Al ritorno vede fino a dieci minuti di campioni e i valori correnti scadono dopo tre secondi. La stima marcia proviene dal firmware del digit. Olio e uscita radiatore sono misure candidate, indicate come non validate.

**Viaggi** mostra durata, campioni e parti dei viaggi archiviati. Selezionare il viaggio per vedere il grafico e scaricare il CSV o l'HTML con dati e grafico incorporati. Il file HTML si apre anche fuori dalla rete E46-Monitor.

L'archivio LittleFS occupa la partizione esistente da 3,375 MiB e ha un budget di 2,75 MiB, conteggiato in blocchi da 4 KiB. La scheda rimuove prima i viaggi conclusi più vecchi. Se restano soltanto viaggi interrotti, rimuove i più vecchi tra quelli. Una registrazione attiva conserva tutte le sue parti. Se da sola esaurisce il budget, la pagina segnala che il salvataggio si è fermato e la vista live prosegue. La scheda conferma periodicamente le scritture, ogni cinque secondi durante la registrazione e alla chiusura. Un'interruzione può perdere i campioni dopo l'ultimo commit. Il recupero mostra i record integri fino al primo record danneggiato e usa il tempo dell'ultimo record disponibile per i viaggi rimasti aperti.

Per provare la stessa interfaccia a dimensioni telefono dal PC, con i dati della cattura MS42 già nel progetto:

```powershell
.\.tools\venv\Scripts\python.exe scripts/ms42_wifi_preview.py
```

Aprire **http://127.0.0.1:8765** e usare la modalità dispositivo degli strumenti sviluppatore. L'anteprima riproduce la cattura con Avvia e mette a disposizione un viaggio completo per verificare gli scaricamenti.

## Registrazione automatica sul PC

Prima del 13 novembre, `Apri-monitor-MS42.cmd` apriva una dashboard che mostrava i dati ma **non li salvava**. Soltanto lo script separato `ms42_live_capture.py` registrava le sessioni: per questo avviare il monitor durante la prova su strada non ha prodotto un log recuperabile.

Ogni viaggio corrisponde a una sessione del monitor: aprirlo prima del viaggio e uscire con Q alla fine. Più cicli L/S nella stessa apertura appartengono allo stesso report.

Ora ogni apertura reale crea automaticamente una cartella univoca in `logs/realtime/`, con data e ora UTC nel nome. Non occorre avviare un secondo programma. La raccolta dei byte parte all'apertura della COM; **L** avvia le letture dell'auto. La demo non apre la seriale e non crea log. L'opzione `--log-dir` cambia la destinazione.

| File della sessione | Contenuto |
|---|---|
| `console.log` | Byte ricevuti dalla scheda, inclusi frame grezzi, errori e righe parziali |
| `events.jsonl` | Righe console e comandi richiesti/inviati con orario UTC e tempo monotono trascorso sul PC |
| `samples.csv` | Una riga per frame valido: timestamp PC, tempo MCU, connessione, RPM, velocità e altri 20 valori già decodificabili, marcia stimata e motivo, più frame esadecimale |
| `session.json` | Porta, origine, inizio/fine, conteggi, errori ed esito della conferma STOP |

Il CSV verifica lunghezza, intestazione e checksum del frame; le righe `MS42_DATA` ripetute non generano campioni aggiuntivi. I valori candidati di olio e radiatore restano esplicitamente tali. Il timestamp PC indica la ricezione, quello MCU è `millis()` e può ripartire o andare in wrap: non sono misure esatte dell'istante fisico di cambiata.

I file vengono aggiornati e scaricati dai buffer del processo durante l'acquisizione, senza aspettare la chiusura. Con Q/Ctrl+C si tenta STOP e si aggiorna l'esito finale. Una chiusura forzata può lasciare `status=open` nel riepilogo e una riga finale incompleta, ma i dati già scritti restano disponibili; non è una garanzia contro perdita di alimentazione del PC. Errori di scrittura sono segnalati e fanno terminare l'acquisizione con un tentativo di STOP; un errore del disco non blocca quel tentativo.

La pulizia del 13 novembre ha conservato sei catture in `logs/reference/` e rimosso 37 vecchi log di build/upload, attese senza dati o verifiche ridondanti. I 14 rapporti hardware in `docs/evidenze/` restano invariati; i loro percorsi interni sono quelli originali. Le sessioni realtime future non vengono cancellate automaticamente.

## Grafico dei log con misure selezionabili

Alla chiusura del monitor o della cattura temporizzata, ogni sessione con almeno un campione valido genera automaticamente `logs/charts/NOME_SESSIONE.html`. Le aperture senza campioni non producono report. Anche un'uscita con errore di collegamento tenta il report dei campioni già salvati, conservando nei metadati l'esito STOP e l'eventuale errore. Un errore nella generazione viene segnalato e non elimina CSV/log.

Gli HTML in `logs/charts/` sono inclusi in Git; aggiungere e committare i nuovi report con `git add logs/charts/*.html` insieme al normale salvataggio del progetto. Non avvengono commit o push automatici durante l'acquisizione. CSV, JSON, log grezzi ed esportazioni SVG/PNG restano locali. Con `--log-dir` personalizzato il report automatico viene scritto nella singola sessione come `report.html`.

**L'HTML è autonomo:** contiene tutte le misure, timestamp, frame grezzi, motivi della stima marcia e metadati della sessione, oltre a stile e JavaScript. Basta copiare il solo HTML su un altro PC e aprirlo nel browser, anche senza rete, CSV o JSON. L'esportazione JSON dal pulsante è facoltativa. I file originali servono soltanto per rigenerare un report.

Dopo una chiusura forzata, oppure per creare gli HTML dei viaggi precedenti, eseguire (su Windows sostituire `python3` con `.\.tools\venv\Scripts\python.exe`):

```bash
python3 scripts/ms42_plot.py --all
```

Il comando salta le sessioni vuote e segnala gli errori continuando con le altre. Ogni report viene sostituito solo dopo aver completato validazione e scrittura. `--all CARTELLA_LOG` cerca le sessioni in una cartella alternativa.

Per generare un grafico offline dell'ultima sessione con campioni:

```powershell
.\.tools\venv\Scripts\python.exe scripts/ms42_plot.py
```

Il comando stampa il percorso HTML in `logs/charts/`: aprirlo nel browser con doppio clic. Il file include i dati e funziona senza rete. Le caselle selezionano le 23 misure; i cursori restringono l'intervallo, con statistiche aggiornate. `Salva SVG` e `Salva PNG` esportano un'immagine della selezione. I pannelli condividono il tempo, con assi verticali distinti per unità; mancanze, riconnessioni e pause oltre tre secondi interrompono le linee. Olio/radiatore restano candidati e la marcia è la stima registrata sul PC. Il generatore verifica i 22 valori decodificati contro i frame originali e non apre la COM.

`Esporta timeline JSON` salva soltanto l'intervallo selezionato e i grafici attivi, nello stesso ordine dello schermo. Il file contiene un array `graphs`: ogni elemento ha titolo, descrizione delle serie con unità/qualifiche e una `timeline` con timestamp UTC, secondi dal primo campione del log e valori numerici originali delle sole serie visibili. I dati mancanti restano `null`; `connected_to_previous` conserva per ogni serie le interruzioni delle linee. La sezione `range` identifica estremi e numero di campioni; sessione e hash identificano il CSV sorgente. Senza grafici attivi il pulsante è disabilitato.

Per scegliere una sessione: `scripts/ms42_plot.py logs/realtime/NOME_SESSIONE`. I grafici sono snapshot: rigenerarli per includere nuovi campioni.

## Test e decodifica senza auto

Un solo ingresso per tutti i test: CMake/CTest. Su Windows, con Visual Studio C++ Build Tools (incluso il componente CMake) e Python 3:

```powershell
.\scripts\test-msvc.cmd
.\build\host-msvc\ms42_decode.exe 1226A0000000000000005B5C545BB0000015C48FEDA078718000800000000000000008080036
```

Lo script rileva Visual Studio tramite `vswhere`, crea `build/host-msvc`, compila otto suite C++ e il decoder, poi esegue CTest con anche i test Python della dashboard. Qualunque errore produce un codice di uscita non nullo. Non serve una cartella build già preparata.

Con CMake, compilatore C++17 e Python 3 già nel PATH, anche su altri sistemi:

```text
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Debug
cmake --build build/host --config Debug
ctest --test-dir build/host -C Debug --output-on-failure
```

Usare directory diverse per compilatori diversi. La CLI `ms42_decode` produce JSON e rifiuta input errati; test e decoder non aprono seriali o rete.

| Suite | Ambito |
|---|---|
| `car_tests` | Store, PID, ISO 9141, navigazione e parser del nucleo |
| `ftdi_tests`, `ftdi_host_tests` | Configurazione, pacchetti di stato, bulk, errori e ciclo USB con mock |
| `ms42_ds2_tests`, `ms42_analog_tests` | Richiesta consentita, eco/framing, conversioni e regressione macro Arduino |
| `ms42_monitor_tests` | Budget, LIVE, STOP, scadenza e disconnessione simulata |
| `ms42_wifi_tests` | Acquisizione e cursori indipendenti, perdita di alimentazione simulata, parti, rotazione ed errori flash |
| `dashboard_tests` | Test Python: presentazione PC, STOP, registrazione, errori disco e seriale simulata; replay della cattura reale tramite fixture locale |

`tests/fixtures/ms42-realtime-console.txt` contiene solo le righe console consumate dalla dashboard, estratte senza modificarle dal log ora conservato in `logs/reference/ms42-realtime-20261112-231719.txt`. Il test non dipende dalla presenza dei log locali. I JSON delle prove hardware sono in `docs/evidenze/`: sono evidenze storiche, non nuove prove né test da eseguire. Le nuove sessioni generano i propri artefatti in `logs/realtime/`.

## Leggere pagine e diagnostica

Nel main `n`/`p` cambiano pagina senza messaggi all'auto. I valori mostrano unità, sorgente ed età; indisponibile e scaduto sono stati distinti. `STATUS` e `DETAIL` riportano diagnostica delle interfacce e logging: comportamento nell'[architettura](ARCHITETTURA.md).

Le sei pagine appartengono al main predefinito ISO 9141/GPIO. Il target monitor usa invece la pagina compatta MS42 e pubblica otto misure nello stesso Store. Non abilitare GPIO per tentare di usare il cavo USB. Display, pausa acquisizione e navigazione da volante restano nella [roadmap](STATO_E_VERIFICHE.md#prossimi-passi).
