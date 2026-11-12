# E46-ESP32

Computer di bordo per BMW E46 320i berlina del 2000, M52TUB20, DME MS42, cambio manuale. Il progetto prima si chiamava **MS42**.

L'MVP scelto è **ESP32-S3 USB-OTG Host → cavo BMW FT232R → DME**, con output PC tramite USB-UART. Console e memoria N16R8 sono state verificate nella sessione del 10 novembre 2026; il backend USB Host FTDI manca ancora e la comunicazione con la vettura non è dimostrata. Le interfacce veicolo restano disabilitate.

- [TLDR](quick_read_TLDR.md): stato, tabella PID e ricerca K-line/DS2.
- [Roadmap](ROADMAP.md): priorità e sviluppi futuri.
- [Guida utente](docs/GUIDA_UTENTE.md): avvio, console e verifiche da eseguire.
- [Prova USB-OTG](docs/PROVA_USB_OTG.md): probe compilato e caricato; host avviato, periferica ancora non riconosciuta.
- [Architettura](docs/ARCHITETTURA.md): spiegazione unica di main.cpp, KLine.h e CarCore.h.
- [Stato ed evidenze](docs/STATO_E_VERIFICHE.md): confronto con lo storico e limiti delle prove.
- [Handoff](docs/LLM_HANDOFF.md): orientamento per proseguire il lavoro.

## Compilazione e test

Con [PlatformIO](https://platformio.org/) installato, dalla cartella del progetto:

```sh
pio run -e esp32s3
pio device monitor -b 115200
```

Il monitor usa la porta seriale disponibile; se necessario, selezionarla con `--port`. Per compilare il probe USB Host separato: `pio run -e esp32s3-usb-probe`. Istruzioni e limiti della prova sono in [Prova USB-OTG](docs/PROVA_USB_OTG.md).

Per i test del nucleo su PC servono CMake e un compilatore C++17:

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build -C Debug --output-on-failure
```

La configurazione locale opzionale si basa su [local_config.example.h](include/local_config.example.h): copiala in `include/local_config.h` e modifica solo i parametri verificati per la propria scheda. Il file locale, le build e gli strumenti installati nel progetto sono esclusi da Git.

[LAST_CHAT.md](LAST_CHAT.md) è la conversazione storica conservata senza modifiche; non è la documentazione aggiornata.
