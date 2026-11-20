# E46-ESP32

Lettura dati della BMW E46 320i prerestyling del 2000, 2.0 150 CV M52TUB20 / MS42 e Getrag S5D 250G, con ESP32-S3 N16R8 e cavo BMW FT232R su USB Host. Output sul PC via COM, registrazione automatica e marcia stimata da giri/velocità. Riepilogo PC fisso con tutti i dati, quattro pagine configurabili, pulsante solo avanti su GPIO4 e driver del digit 5161BS. Digit, pagine e pulsante provati dall'utente. La prova su strada del 13 novembre ha evidenziato interruzioni della marcia sotto accelerazione: correzione v3 verificata offline e caricata il 14 novembre, ancora da collaudare con una prova annotata su strada. Un display fisico per le pagine richiederà il proprio renderer.

Il monitor MS42 supporta letture esplicite e modalità continua LIVE. Ultima prova dell'auto: 928 campioni su strada e STOP, il 13 novembre 2026. **Sulla scheda è caricato il monitor MS42 con digit integrato**, aggiornato il 14 novembre con la stima marcia v3: il CMD mostra la marcia trasmessa dall'ESP32, la stessa del display. Upload e console verificati; il controllo passivo immediatamente successivo ha rilevato FTDI non pronto e nessun dato vettura acquisito. Stato del firmware, prove e limiti sono in [Stato e verifiche](docs/STATO_E_VERIFICHE.md).

La nuova correzione **v4** recupera altri vuoti in accelerazione nei replay dei due viaggi del 14 novembre; verificata offline, ancora da caricare. Risultati e limiti nello stato collegato sopra.

## Da dove partire

| Documento | Contenuto |
|---|---|
| [Guida utente](docs/GUIDA_UTENTE.md) | Build, console, monitor PC e test offline |
| [Stato e prossimi passi](docs/STATO_E_VERIFICHE.md) | Firmware caricato, evidenze, limiti e roadmap |
| [Hardware e dati vettura](docs/APPUNTI_HARDWARE.md) | Scheda, collegamenti, ruote e rapporti; riferimento corrente 225/45 R17 |
| [Architettura](docs/ARCHITETTURA.md) | Componenti, configurazione e percorso ISO 9141/GPIO |
| [FTDI](docs/FTDI_BACKEND.md) | Trasporto USB e riconnessione |
| [DS2](docs/MS42_DS2_PROBE.md) · [Decoder](docs/MS42_ANALOG_DECODING.md) · [Monitor](docs/MS42_MONITOR.md) | Contratti dei tre livelli MS42 |

## Dashboard Wi-Fi

Il target `esp32s3-ms42-wifi` aggiunge una dashboard per il telefono su `http://192.168.4.1`, con dati in diretta, storico di dieci minuti e viaggi salvati sulla scheda. Il telefono si collega alla rete `E46-Monitor` con la password mostrata sulla console. [Configurazione e anteprima con catture reali](docs/GUIDA_UTENTE.md#dashboard-wi-fi-e-viaggi-sulla-scheda).

L’app Android nativa aggiunge preset modificabili, sincronizzazione dei viaggi e diagnostica offline. [Build e uso dell’app Android](docs/GUIDA_UTENTE.md#app-android-e46-monitor).

## Avvio PC e report dei viaggi

Su EndeavourOS: `sudo pacman -Syu --needed python python-pyserial`, poi `bash Apri-monitor-MS42.sh --list-ports` e `bash Apri-monitor-MS42.sh --port /dev/ttyACM0` con la porta rilevata. Su Windows resta `Apri-monitor-MS42.cmd`. [Installazione, permessi e build Linux](docs/GUIDA_UTENTE.md#avvio-su-linux--endeavouros).

Ogni sessione con campioni produce alla chiusura un HTML autonomo in `logs/charts/`, incluso nei file versionabili con Git: dati, grafici e metadati sono incorporati, senza bisogno del JSON o CSV originale. `python3 scripts/ms42_plot.py --all` rigenera i report dei viaggi già registrati. [Dettagli](docs/GUIDA_UTENTE.md#grafico-dei-log-con-misure-selezionabili).

## Test offline

Su Windows con Visual Studio C++ Build Tools, componente CMake e Python 3:

```powershell
.\scripts\test-msvc.cmd
```

Un solo comando compila otto suite C++, il decoder CLI ed esegue anche i test Python. Non apre COM e non interroga l'auto. Comandi CMake multipiattaforma nella [guida](docs/GUIDA_UTENTE.md#test-e-decodifica-senza-auto).

Pagine, ordine, layout e cablaggio sono in [config/display.json](config/display.json). [Uso e anteprime](docs/GUIDA_UTENTE.md#pagine-configurabili-e-pulsante) · [collegamento pulsante e 5161BS](docs/APPUNTI_HARDWARE.md#pulsante-e-digit-5161bs).

## Organizzazione

- `src/`, `include/`, `lib/`: firmware e logica condivisa.
- `scripts/`: build, test e strumenti PC.
- `tests/`: test automatici, mock USB e fixture minime riproducibili.
- `docs/evidenze/`: catture e validazioni hardware storiche in JSON.
- `logs/realtime/`: registrazione automatica del monitor PC, una cartella per sessione; catture locali escluse da Git.
- `logs/charts/`: report HTML autonomi dei viaggi, conservati in Git; esportazioni e file di servizio restano locali.
- `logs/reference/`: sei log storici rappresentativi; i rapporti hardware restano in `docs/evidenze/`.
- `Photo/`: tutte le immagini del progetto, con nomi descrittivi; include [ruote e rapporti](Photo/e46-rapporti-cambio-differenziale-ruote-16-17.jpg), foto della scheda e schemi.

Aggiornare lo stato in un solo documento e collegarlo dalle specifiche. Le prove software non sostituiscono quelle hardware. Archivio, backup e trascrizione della vecchia chat sono stati rimossi su richiesta; non crearne nuove copie nella repo.
