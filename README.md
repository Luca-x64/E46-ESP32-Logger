# E46 Monitor

Monitor di sola lettura per la BMW E46 320i del 2000 con DME MS42. L’ESP32-S3 legge la centralina tramite il cavo FT232R e può mostrare i dati su OLED, display a sette segmenti, PC e browser. Il firmware Wi-Fi registra i viaggi sulla scheda. L’app Android è inclusa come sorgente.

## Da dove partire

| Se devi | Leggi |
|---|---|
| Compilare, caricare e provare una build | [Guida operativa](docs/GUIDA_UTENTE.md) |
| Configurare il pannello o verificare il cablaggio | [Hardware e dati della vettura](docs/APPUNTI_HARDWARE.md) |
| Modificare il codice e capire come provarlo | [Architettura e manutenzione](docs/ARCHITETTURA.md) |
| Controllare USB, DS2, tempi o conversioni | [Riferimento MS42](docs/MS42.md) |
| Compilare e installare l’app | [Installazione APK](docs/INSTALLAZIONE_APK.md) |
| Sapere quale build è stata caricata e cosa resta da verificare | [Stato ed evidenze](docs/STATO_E_VERIFICHE.md) |

Il pannello parte con i GPIO non assegnati. Impostali in [config/display.json](config/display.json) e prova i componenti con `esp32s3-oled-demo` prima di passare a `esp32s3-ms42-wifi`. Il target Wi-Fi avvia la lettura quando il FTDI è pronto. [Scelta del firmware e collaudo](docs/GUIDA_UTENTE.md#scegliere-il-firmware)

## Verifica rapida su PC

Con Python 3 e Visual Studio C++ Build Tools, incluso CMake, esegui da Windows:

```powershell
.\scripts\test-msvc.cmd
```

Il comando esegue CTest con le suite C++ e Python usando dati simulati e catture locali. [Comandi multipiattaforma](docs/GUIDA_UTENTE.md#test-e-decodifica-senza-auto)
