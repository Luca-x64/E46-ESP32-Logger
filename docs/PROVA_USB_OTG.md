# Registro delle prove USB Host

Cronologia delle prove dell'11–12 novembre 2026. Per il firmware caricato e le verifiche correnti usare [stato ed evidenze](STATO_E_VERIFICHE.md); per riprodurre le modalità usare la [guida](GUIDA_UTENTE.md). Non è una procedura di cablaggio.

| Fase | Risultato e fonte |
|---|---|
| 11 novembre: primo probe su COM5 | Build/upload e stack host avviati; nessuna periferica enumerata. [Upload](../logs/usb-probe-upload-2026-11-11.txt), [console](../logs/usb-probe-console-2026-11-11.txt), [riconnessione](../logs/usb-probe-reconnect-2026-11-11.txt) |
| Controprova SanDisk su PC | Periferica riconosciuta: [log](../logs/usb-sandisk-pc-2026-11-11.txt). Non prova del percorso OTG ESP32 |
| 12 novembre: dopo ponte USB-OTG | Utente riferisce enumerazione/riconnessione SanDisk e FTDI `0403:6001`; identificazione e misure precedenti negli [appunti hardware](APPUNTI_HARDWARE.md) |
| Primo firmware FTDI | [Upload](../logs/ftdi-upload-2026-11-12.txt) riuscito; inizialmente `devices=0` nella [console](../logs/ftdi-console-2026-11-12.txt) e nella [prova di riconnessione](../logs/ftdi-reconnect-2026-11-12.txt) |
| Power cycle e hotplug FTDI | [FTDI pronto](../logs/ftdi-powercycle-2026-11-12.txt), stati bulk senza errori; [un hotplug](../logs/ftdi-hotplug-2026-11-12.txt) con `connects=2 disconnects=1`, senza reset MCU |
| Sola enumerazione | [Upload](../logs/usb-enumeration-upload-2026-11-12.txt), [console iniziale senza device](../logs/usb-enumeration-console-2026-11-12.txt), [collegamento auto inizialmente senza device](../logs/usb-enumeration-car-ignition-off-2026-11-12.txt) |
| Ripristino e collegamento auto | [Banco dopo power cycle](../logs/usb-enumeration-bench-powercycle-2026-11-12.txt): FTDI enumerato. [Dopo collegamento dichiarato alla 20 poli, quadro spento](../logs/usb-enumeration-car-connected-2026-11-12.txt): enumerazione stabile, vendor FTDI e bulk disabilitati |
| Payload reali successivi | Letture MS42 con quadro acceso e motore spento: [prima transazione](MS42_DS2_PROBE.md#prima-lettura-reale-riuscita---12-novembre-2026), [dieci campioni](MS42_EXTENDED_READINGS.md) |

Il power cycle ha ripristinato l'enumerazione, ma la causa dei precedenti `devices=0` non è dimostrata. La cattura hotplug contiene lo stato dopo il gesto, non tutti i messaggi durante il distacco; prova un ciclo, non uno stress test.

Le prime prove FTDI verificavano solo configurazione e stati, senza loopback disponibile. Le transazioni DS2 successive dimostrano payload reali IN/OUT, ma non misurano indipendentemente il baud né certificano alimentazione, revisione PCB o comportamento di ogni guasto. Non ponticellare pin del cavo BMW per ricavare un loopback.
