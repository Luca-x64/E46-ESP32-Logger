# Hardware e dati della vettura

## Scheda e collegamenti

- **Auto:** BMW E46 320i berlina prerestyling del 2000, M52TUB20 2.0 da 150 CV, DME MS42 e Getrag S5D 250G, identificati dall’utente.
- **Scheda:** ESP32-S3-WROOM-1 N16R8, flash 16 MB e PSRAM OPI 8 MB. Disposizione compatibile con YD-ESP32-S3. [Foto fronte](../Photo/esp32-s3-n16r8-fronte-2026-11-11.jpg) · [Foto retro](../Photo/esp32-s3-n16r8-retro-ponte-usb-otg-2026-11-11.jpg) · [Schema di famiglia V1.4](../Photo/yd-esp32-s3-schema-elettrico-v1.4.png)

```text
PC ── USB-UART / porta COM ── ESP32-S3 ── USB/OTG host ── FT232R BMW ── adattatore 20 poli
                                    ├── pulsante GPIO
                                    ├── OLED SSD1309 I²C
                                    └── digit LED, segmenti a–g
```

Il bridge USB-UART serve per upload e console a 115200 baud. Il cavo BMW USB-K+DCAN usa la porta nativa USB/OTG. Il FT232R è stato riconosciuto come `0403:6001` con `bcdDevice=0600`. [Contratto del trasporto](MS42.md#usb-host-e-ft232r)

Il 12 novembre 2026 l’utente ha riferito di aver chiuso il ponte **USB-OTG**. Le prove successive hanno ottenuto enumerazione e letture MS42. Prima del ponte, con alimentazione da COM, le due piazzole misuravano circa 4,6 V e 1 V verso GND. L’identificazione della revisione PCB e il VBUS sotto carico restano da verificare. `IN-OUT` è una piazzola distinta. Qualunque modifica all’alimentazione richiede lo schema dell’esemplare. Con il ponte chiuso, alimenta da una sola sorgente finché non hai verificato l’isolamento delle porte. [Riferimento YD](https://github.com/vcc-gnd/YD-ESP32-S3) · [Cattura di riconnessione FTDI](../logs/reference/ftdi-hotplug-2026-11-12.txt)

## Configurazione del pannello

Usa [config/display.json](../config/display.json) come fonte per il cablaggio attuale. Tutti i GPIO partono a `-1`. Scegli pin esposti sulla scheda e separa sempre i numeri GPIO dai numeri dei piedini del componente.

| Voce JSON | Impostazione |
|---|---|
| `button.gpio`, `active_low`, `debounce_ms` | GPIO o `-1`. `true` per pulsante verso GND con pull-up, `false` verso 3,3 V con pull-down. Antirimbalzo 10–200 ms, predefinito 35 |
| `oled.enabled`, `scl`, `sda` | Abilita il modulo SSD1309 128×64 dopo aver assegnato clock e dati. Verifica alimentazione del modulo e livelli I²C a 3,3 V |
| `oled.address`, `rotate_ms` | `0` per autodetect oppure `60`/`61` per `0x3C`/`0x3D`. Intervallo senza pulsante in ms, predefinito 8000, `0` disabilita la rotazione |
| `gear_digit.enabled`, `common`, `segments` | Per una cifra con segmenti separati. Assegna sette GPIO distinti e usa `anode` o `cathode` secondo il componente |

Il validatore rifiuta pin duplicati, configurazioni incomplete e pin riservati da questo profilo. Evita memoria, USB, strapping, console UART e RGB della scheda. Sul pulsante a quattro piedini usa due contatti di coppie diverse. Verifica la coppia premendo il pulsante a circuito spento. [GPIO ESP32-S3](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32s3/api-reference/peripherals/gpio.html) · [Datasheet SSD1309](https://www.buydisplay.com/download/ic/SSD1309.pdf)

### Pulsante e digit 5161BS

Il seguente cablaggio è il riferimento storico della demo del 13 novembre. Verifica modello e polarità del componente prima di riprenderlo. Con anodo comune il firmware accende i segmenti portando le uscite a LOW. Con catodo comune le porta a HIGH. Usa una resistenza in serie per ogni segmento e livelli compatibili con i GPIO.

| Segmento o funzione | Piedino del 5161BS | Collegamento provato |
|---|---|---|
| a, b, c, d, e, f, g | 7, 6, 4, 2, 1, 9, 10 | GPIO 13, 14, 10, 9, 3, 12, 11, ciascuno tramite 330 Ω |
| Anodi comuni | 3, 8 | 3,3 V |
| Punto decimale | 5 | Scollegato |
| Pulsante | Due contatti separati | GPIO4 e GND |

Vista frontale, con cifra diritta e punto in basso a destra, fila superiore `10 9 8 7 6` e inferiore `1 2 3 4 5`. Con `STRAP_JTAG_SEL=0`, verificato sulla scheda usata, GPIO3 è ammesso per SCL dell’OLED oppure per il segmento `e` del cablaggio storico. Il validatore impedisce di assegnarlo a entrambi. GPIO46 è escluso. [Datasheet 5161BS](https://www.ledtoplite.com/uploadfile/2014/0808/20140808114932726.pdf) · [Prova delle cifre](evidenze/5161bs-demo-2026-11-13.json)

## Ruote e rapporti della vettura

Il codice usa **225/45 R17**, diametro nominale 634,3 mm, circonferenza 1992,712 mm e differenziale 3,45. L’alternativa registrata è 205/55 R16, diametro 631,9 mm. Rapporti avanti Getrag S5D 250G usati nel calcolo: **4,23 / 2,52 / 1,66 / 1,22 / 1,00**. Il dato R 4,04 è documentale. [Foto dei rapporti](../Photo/e46-rapporti-cambio-differenziale-ruote-16-17.jpg) · [Parametri del codice](../scripts/ms42_gear.py)

La velocità teorica si calcola con `rpm × 60 × circonferenza_mm / (rapporto_marcia × differenziale × 1 000 000)`. La ruota reale va valutata sotto carico. La velocità MS42 è senza segno e i rapporti di prima e retro sono troppo vicini per identificarne il verso in modo affidabile. R e N richiedono un segnale indipendente. Sul connettore radio BMW, *terminale R* indica alimentazione accessori della chiave. [Stato della calibrazione](STATO_E_VERIFICHE.md#stima-marcia)

## Installazione a bordo

Da definire alimentazione automotive protetta, sorgente sottochiave e comportamento allo spegnimento. Le prove conservate usano il collegamento FTDI. CAN, I/K-bus abitacolo e una K-line diretta richiedono interfacce elettriche dedicate. Per il percorso attuale usa il cavo BMW e l’adattatore, senza trasferire segnali a livello veicolo sui GPIO. [Verifiche aperte](STATO_E_VERIFICHE.md#prossimi-passi)
