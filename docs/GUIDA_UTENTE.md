# Guida utente

Per sapere cosa è caricato e verificato consultare [stato ed evidenze](STATO_E_VERIFICHE.md). I comandi seguenti sono istruzioni riproducibili, non operazioni eseguite dal riordino.

## Scegliere la modalità

| Ambiente PlatformIO | Funzione | Invii diagnostici |
|---|---|---|
| `esp32s3-usb-enumeration` | Enumerazione e connessioni USB; FTDI escluso | Nessuno; restano le operazioni USB standard |
| `esp32s3-usb-probe` | Configurazione FTDI 9600 8N1, ricezione bulk/stati | Nessuno: nessun comando TX esposto |
| `esp32s3-ms42-probe` | FTDI 9600 8E1 e comando analogico MS42 | Una richiesta per comando esplicito |
| `esp32s3-ms42-monitor` | Main con FTDI/DS2, Store e monitor compatto | READ, ciclo limitato START o continuo LIVE espliciti |
| `esp32s3` | Main predefinito e console pagine precedenti | Bus GPIO e USB DS2 disabilitati |

Modalità alternative: richiedono compilazione e upload, non sono commutabili dalla console. Leggere il banner della scheda per identificare quella attiva.

## Compilazione e upload Windows

Dalla cartella progetto, lo [script](../scripts/usb-host-probe.ps1) usa `.tools/venv`, cache `.platformio-windows` e build `.pio-windows/build`, separate dai pacchetti Linux precedenti. Senza `-Upload` compila soltanto:

```powershell
.\scripts\usb-host-probe.ps1 -EnumerationOnly
.\scripts\usb-host-probe.ps1
.\scripts\usb-host-probe.ps1 -Ms42Read
.\scripts\usb-host-probe.ps1 -Ms42Monitor
```

Per caricare aggiungere `-Upload -Port COM5`. `-RestoreMain` seleziona il main predefinito. Le quattro opzioni `-RestoreMain`, `-EnumerationOnly`, `-Ms42Read` e `-Ms42Monitor` sono mutuamente esclusive. Chiudere i monitor che occupano COM5 prima dell'upload. COM5 è la porta osservata nella sessione, non un identificativo universale.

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

Attendere `ready=yes`. Un comando troppo precoce o in errore è rifiutato, senza accodamento. STOP/START non rinnova il budget. LIVE è una scelta esplicita che permette di proseguire oltre dieci tentativi, senza azzerare il contatore. Dopo errore o riconnessione non riparte automaticamente. Il monitor ha una pagina compatta; `n`/`p` non la cambiano. `data=stale` indica più di tre secondi dall'ultimo campione; `disconnected_or_error` invalida il dato immediatamente. Dettagli e limiti nella [specifica monitor](MS42_MONITOR.md).

Per registrare una prova realtime di 60 secondi e inviare STOP al termine, dopo aver verificato le condizioni dell’auto:

```powershell
.\.tools\venv\Scripts\python.exe .\scripts\ms42_live_capture.py --port COM5 --seconds 60
```

Lo script salva log grezzo e riepilogo in `logs` e `tests/data`. Ctrl+C tenta STOP e ne osserva l’esito. Chiudere semplicemente una console seriale non ferma il firmware: inviare `STOP_MS42` prima di terminarla.

## Terminale compatto sul PC

Aprire [Apri-monitor-MS42.cmd](../Apri-monitor-MS42.cmd) con doppio clic, oppure dalla cartella del progetto:

```powershell
.\.tools\venv\Scripts\python.exe .\scripts\ms42_dashboard.py --port COM5
```

Mostra giri, velocità e temperatura acqua nella stessa schermata, circa una volta al secondo. La temperatura olio resta `-- non validata`: il campo candidato non viene promosso a misura confermata. Non servono modifiche o upload del firmware già caricato con LIVE.

- **L**: avvia letture continue, dopo aver verificato collegamento e condizioni della vettura.
- **S**: invia STOP.
- **Q** oppure **Ctrl+C**: invia STOP, attende conferma e chiude la COM.

L'apertura è passiva: non avvia letture né resetta volontariamente la scheda. Chiudere prima altri programmi che usano COM5. Dati scaduti, perdita console o disconnessione diventano `--`, non zero. Uscire con Q e controllare `STOP confermato`; chiusura forzata della finestra o perdita della COM non garantiscono l'invio di STOP.

Anteprima senza collegamento all'auto:

```powershell
.\.tools\venv\Scripts\python.exe .\scripts\ms42_dashboard.py --demo --once
```

Verifica eseguita: sette test Python, inclusa riproduzione del log dei 60 campioni, scadenza, disconnessione e conferma STOP simulata; anteprima testuale verificata. Il nuovo terminale interattivo non è ancora stato provato live sulla vettura. Il firmware LIVE sottostante ha la prova hardware già riportata nello stato.

## Test e decodifica senza auto

Con MSVC Build Tools nella posizione prevista dagli script e cartella `build` esistente:

```powershell
.\scripts\test-ftdi-msvc.cmd
.\scripts\test-msvc.cmd
.\build\ms42_decode.exe 1226A0000000000000005B5C545BB0000015C48FEDA078718000800000000000000008080036
```

Il primo script esegue test FTDI/host/DS2/analogici/monitor e compila il decoder; il secondo verifica il nucleo. La CLI produce JSON, non apre seriali o rete. Input errato: stderr e codice diverso da zero. In alternativa usare [CMake](../CMakeLists.txt), con una nuova directory di build se quella precedente appartiene a un altro compilatore.

## Leggere pagine e diagnostica

Nel main `n`/`p` cambiano pagina senza messaggi all'auto. I valori mostrano unità, sorgente ed età; indisponibile e scaduto sono stati distinti. `STATUS` e `DETAIL` riportano diagnostica delle interfacce e logging: comportamento nell'[architettura](ARCHITETTURA.md).

Le sei pagine appartengono al main predefinito ISO 9141/GPIO. Il target monitor usa invece la pagina compatta MS42 e pubblica otto misure nello stesso Store. Non abilitare GPIO per tentare di usare il cavo USB. Display, pausa acquisizione e navigazione da volante restano nella [roadmap](../ROADMAP.md).
