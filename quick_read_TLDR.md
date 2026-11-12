# Riferimento PID e tempi del firmware principale

Per una lettura rapida del progetto usare il [README](README.md); per le prove reali lo [stato corrente](docs/STATO_E_VERIFICHE.md). Questo file conserva il riferimento ISO 9141/Mode 01 del main: i PID sotto non sono la mappa dei dati letti via USB DS2. Per quella usare il [decoder MS42](docs/MS42_ANALOG_DECODING.md).

## PID diagnostici implementati

I PID identificano i parametri richiesti alla centralina tramite OBD Mode 01. I numeri seguenti sono esadecimali: non sono pin fisici.

| PID | Segnale | Unità |
|---|---|---|
| `0x04` | Carico motore calcolato | % |
| `0x05` | Temperatura liquido refrigerante | °C |
| `0x06` | Correzione carburante breve termine, banco 1 (STFT) | % |
| `0x07` | Correzione carburante lungo termine, banco 1 (LTFT) | % |
| `0x08` | Correzione carburante breve termine, banco 2 (STFT) | % |
| `0x09` | Correzione carburante lungo termine, banco 2 (LTFT) | % |
| `0x0C` | Giri motore | rpm |
| `0x0D` | Velocità veicolo | km/h |
| `0x0F` | Temperatura aria aspirata | °C |
| `0x10` | Portata massica aria (MAF) | g/s |
| `0x14`–`0x17` | Tensione sonde O2, slot 1–4 rispettivamente | V |
| `0x24`–`0x27` | Rapporto di equivalenza sonde wideband, slot 1–4 rispettivamente | Rapporto adimensionale |
| `0x42` | Tensione centralina | V |
| `0x46` | Temperatura ambiente | °C |
| `0x5C` | Temperatura olio motore | °C |

I PID `0x00`, `0x20` e `0x40` servono invece a scoprire i parametri supportati, rispettivamente negli intervalli `0x01`–`0x20`, `0x21`–`0x40` e `0x41`–`0x60`. Le interrogazioni successive avvengono solo se indicate dalla bitmap precedente.

**Implementato nel firmware non significa disponibile sulla tua MS42:** il driver interroga solo i parametri dichiarati supportati dalla centralina. In particolare, temperatura olio e wideband non sono garantite. Gli slot delle sonde non sono ancora associati a banco/sensore fisico verificato. La tensione O2 non viene convertita in rapporto lambda.

Fonti nel progetto:

- [CarCore.h, funzione decodePid()](lib/CarCore/CarCore.h): associazione PID, misura e conversione implementata.
- [KLine.h, lista pids e funzione next()](lib/CarCore/KLine.h): parametri interrogati e scoperta dei PID supportati.
- [Architettura, contratti dei dati](docs/ARCHITETTURA.md#contratti-dei-dati): limiti di interpretazione delle sonde e delle misure.

## Tempi di lettura K-line e possibilità DS2

Nel main ISO 9141 i 150 ms sono una pausa configurabile dopo la transazione, non un limite dimostrato della MS42. Anche il minimo di 55 ms accettato dalla validazione non certifica la compatibilità sulla vettura. Il [datasheet ELM327, PP 1D, pagina 73](https://www.elmelectronics.com/wp-content/uploads/2017/01/ELM327DS.pdf) riporta una pausa P3 normalmente di circa 59 ms: riferimento di implementazione, non durata totale della nostra lettura.

Il probe DS2 separato legge più dati nella stessa risposta; usa limiti propri descritti nella [specifica](docs/MS42_DS2_PROBE.md). Non modifica `pollMs` del main. Il vecchio appunto “DS2 non implementato” è superato.

Fonti della ricerca precedente, conservate senza nuova verifica esterna in questo riordino:

- [Definizione MS42 ALDLdroid](https://github.com/ChrisHolmgaard/ALDLdroid/blob/main/BMW%20MS42%20-%20standard.adx): origine della mappa analogica usata dal decoder; non prova di ogni sensore della vettura.
- [Logger.S](https://www.ms4x.net/index.php?title=Logger.S): dichiara fino a 33 Hz su MS42/MS43 nelle proprie configurazioni. Non è una prestazione raggiunta qui e non si ottiene impostando `pollMs=30`.
- [MS4X TunerPro](https://ms4x.net/index.php?title=TunerPro_Data_Logging): descrive condizioni per il cambio baud prima dell'avviamento. Il nostro probe resta a 9600 baud e non invia quel comando.

La frequenza interna di aggiornamento dei sensori non si deduce dalla sola frequenza delle risposte. Prove al minimo e INPA restano rinviate come indicato nella [roadmap](ROADMAP.md).
