
# E46 Monitor

Monitor di sola lettura per la BMW E46 320i del 2000 con DME MS42. L’ESP32-S3 acquisisce i dati via FT232R e li mostra su OLED, display a sette segmenti e console PC. Il firmware Wi-Fi aggiunge dashboard Web, aggiornamento OTA e archivio dei viaggi. I sorgenti Android permettono di consultare e sincronizzare i viaggi.

<img width="960" height="1280" alt="5852905376720818521" src="https://github.com/user-attachments/assets/c98f2991-12ce-400f-bdcf-e8930fe1fd6a" />
<img width="3000" height="4000" alt="PXL_20261205_142920882" src="https://github.com/user-attachments/assets/9a978481-b221-4f66-9642-3be083d1e3ad" />
<img width="3000" height="4000" alt="PXL_20261206_154558861" src="https://github.com/user-attachments/assets/6631f617-312a-4565-b3b0-f12330e0813d" />

[![Guarda il video](https://img.youtube.com/vi/tyJo-NBRgyg/0.jpg)](https://youtube.com/shorts/tyJo-NBRgyg)

https://www.youtube.com/shorts/tyJo-NBRgyg

## Da dove partire

| Se devi | Leggi |
|---|---|
| Compilare, caricare e usare il monitor | [Guida operativa](docs/GUIDA_UTENTE.md) |
| Configurare il pannello o verificare il cablaggio | [Hardware e dati della vettura](docs/APPUNTI_HARDWARE.md) |
| Orientarti fra firmware, Web, PC e Android | [Architettura e manutenzione](docs/ARCHITETTURA.md) |
| Controllare USB, DS2, tempi o conversioni | [Riferimento MS42](docs/MS42.md) |
| Consultare profili TunerPro, calibrazioni e adattamenti carburante | [Centralina MS42](centralina/README.md) |
| Compilare e installare l’app | [Installazione APK](docs/INSTALLAZIONE_APK.md) |
| Consultare lo stato del progetto | [Stato e verifiche](docs/STATO_E_VERIFICHE.md) |

Il target predefinito `esp32s3-ms42-monitor` acquisisce su comando. Il target `esp32s3-ms42-wifi` avvia l’acquisizione automaticamente quando il collegamento è pronto. Il target separato `esp32s3` offre la predisposizione per CAN in ascolto, K-Line diretta e I-bus, disabilitati nel profilo standard. [Scelta del firmware](docs/GUIDA_UTENTE.md#scegliere-il-firmware)

## License

Licensed under the [PolyForm Noncommercial License 1.0.0](https://polyformproject.org/licenses/noncommercial/1.0.0).

**Author:** [Luca](https://github.com/TUO-USERNAME)

Commercial use, sale and commercial redistribution are prohibited without prior written permission.
