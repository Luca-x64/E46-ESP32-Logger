# E46-ESP32

Lettura dati della BMW E46 320i del 2000, M52TUB20 / MS42, tramite cavo BMW FT232R e USB Host di un ESP32-S3 N16R8. Output sul PC attraverso la porta COM; display e installazione definitiva sono sviluppi futuri.

**Stato al 12 novembre 2026:** trasporto FTDI e letture DS2 riusciti a motore spento. Il decoder corretto è stato verificato anche sulla scheda, confrontando 23 campi con il risultato offline. Integrato un [monitor nel main](docs/MS42_MONITOR.md), con acquisizione esplicita e limitata, timestamp e dati scaduti. Stato del firmware caricato e limiti hardware nel riferimento sotto.

## Dove leggere

| Documento | Contenuto |
|---|---|
| [Stato ed evidenze](docs/STATO_E_VERIFICHE.md) | Stato corrente, prove effettuate e limiti: riferimento unico |
| [Guida utente](docs/GUIDA_UTENTE.md) | Modalità, compilazione, console e test |
| [Roadmap](ROADMAP.md) | Prossimi passi e requisiti futuri |
| [Handoff](docs/LLM_HANDOFF.md) | Ripresa del lavoro senza rileggere lo storico |
| [Monitor MS42](docs/MS42_MONITOR.md) | Integrazione nel main, acquisizione e dati |
| [Backend FTDI](docs/FTDI_BACKEND.md) | Contratto del trasporto USB |
| [Probe MS42](docs/MS42_DS2_PROBE.md), [decoder](docs/MS42_ANALOG_DECODING.md) | Protocollo e interpretazione dei campi |
| [Dieci letture estese](docs/MS42_EXTENDED_READINGS.md) | Rapporto della prova e risultati corretti |
| [Architettura](docs/ARCHITETTURA.md), [riferimento PID](quick_read_TLDR.md) | Nucleo e percorso ISO 9141/GPIO del main predefinito |
| [Appunti hardware](docs/APPUNTI_HARDWARE.md), [prove USB](docs/PROVA_USB_OTG.md) | Identificazione, misure riferite e cronologia USB |

## Regola documentale

Aggiornare le sezioni esistenti quando cambia lo stato, senza premettere nuovi resoconti contraddittori. Lo stato corrente vive in un solo documento; guide e specifiche descrivono uso e contratti. Log e fixture conservano le prove originali; i rapporti datati spiegano le correzioni senza alterarle.

Il [backup precedente alla sintesi](archivio/README.md) conserva integralmente i documenti riscritti. Le istruzioni precedenti restano revocate come indicato in [AGENTS.md](AGENTS.md).
