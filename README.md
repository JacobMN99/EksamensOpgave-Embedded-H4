
# EksamensOpgave (My_Project)

Embedded C-projekt til **ATmega328PB** (16 MHz målt på boardet), bygget med XC8 i MPLAB for VS Code og debugget via mEDBG.

Opgavebeskrivelsen ligger i [res/Embedded Lars Opgave.pdf](res/Embedded%20Lars%20Opgave.pdf).

## Hvad programmet gør

| Krav i opgaven | Løsning |
|----------------|---------|
| Mindst 2 x DHT22 | DHT22 #1 på **PD4** og #2 på **PD5**. Driveren (`dht22.c`) beskriver hver sensor med pointere til DDR/PORT/PIN, så samme kode læser alle sensorer. |
| Timer Interrupt (500 ms - 1 s) | **Timer 1** i CTC-mode giver et interrupt hver `TIMER_INTERRUPT_MS` = 1000 ms ([ProjectDefines.h](include/ProjectDefines.h)). |
| Målinger *i forbindelse med* Timer Interruptet (bogstaveligt) | `Dht22_Read()` kaldes **inde i** `ISR(TIMER1_COMPA_vect)` i [measurement.c](src/measurement.c). ISR'en er `ISR_NOBLOCK`, så UART-, knap- og 1 ms-interrupts stadig kan køre i de ca. 12 ms målingerne tager. DHT22-pulserne tidsmåles med Timer 2, så de korte afbrydelser ikke ødelægger aflæsningen. |
| Rød/grøn LED toggles i hvert Timer Interrupt | Rød **PB0**, grøn **PB1**. Begge bits toggles i én skrivning (`PORTB ^= ...`), så de altid er modsatte. |
| Målinger øverst i displayet (SSD1306) | Linje 1-2: `1 T: 23,8°C F:44,5%`. Gradtegnet er lagt ind som et ekstra tegn (0x7F) i fonten i [ssd1306.c](src/ssd1306.c). |
| Målinger på begge UART's (CP2102) | Hver måling skrives på **UART0 (mEDBG)** og **UART1 (CP2102)**, fx `[00:01:02] DHT1 T: 23,8 C  F: 44,5 %`. Begge UART's er interrupt-drevne med ringbuffere. |
| Slå DHT22 #2 fra/til med UART-kommando | **UART0**: `1` = til, `0` = fra, `?` = hjælp (og genstart af displayet, med status `Display: OK` / `svarer ikke`). Når #2 er slået fra, måles den ikke, og linje 2 viser `2 off`. |
| 2 eksterne knapper til DHT22 #2 | **PD2 (INT0)** = til, **PD3 (INT1)** = fra. 50 ms debounce med Timer 0. |
| LED 3 fra PC uanset port og bit | **UART1**: `B2=1`, `D7=0`, `C3=T` (vælger pin og tænder/slukker/toggler) eller bare `1` / `0` / `T` for den valgte pin. LED'en beskrives med **pointere** til PORT- og DDR-registret ([led_control.c](src/led_control.c)), så samme kode virker på port B, C, D og E. Optagede pins afvises. |
| Brug alle linjer i displayet | Displayet er et **128×32-modul med 4 linjer**. Programmet har 8 rækker, som deles om linjerne, se herunder. |

### Display

Displayet er et SSD1306 på **128×32 pixels = 4 linjer á 21 tegn** (`SSD1306_HEIGHT` i [ssd1306.h](include/display/ssd1306.h)).
Linje 1-2 viser altid de to DHT22'ere, som opgaven kræver. Linje 3-4 skifter hvert 3. sekund
(`DISPLAY_PAGE_SECONDS` i [main.c](src/main.c)) mellem tre sider: række 3-4, 5-6 og 7-8 herunder.
Ved en kommando eller et knaptryk vises side 3 (LED 3 og seneste hændelse) med det samme.
Sættes `SSD1306_HEIGHT` til 64, vises alle 8 rækker på én gang på et 128×64-display.

```
1 T: 23,8°C F:44,5%     DHT22 #1
2 T: 23,6°C F:45,0%     DHT22 #2  (eller "2 off")
Gns T:23,7°C F:44,8%    gennemsnit af de målte sensorer
Min:21,0° Max:24,2°     laveste/højeste temperatur siden start
Tid 00:12:34 #123       tid siden start og antal målinger
Fejl D1:0 D2:0          fejlede aflæsninger pr. sensor
LED3 PB2: TAENDT        LED 3's pin og tilstand
> B2=1 ok               seneste kommando / knaptryk
```

### Målefrekvens

DHT22's datablad kræver mindst 2 s mellem to målinger på samme sensor. Derfor måles der i hvert 2. Timer Interrupt (`DHT_MEASURE_EVERY_N_INTERRUPTS = 2`), mens LED'erne toggles i **hvert** interrupt. Sæt den til `1`, hvis der skal måles i hvert interrupt.

## Tilslutning

| Ben på ATmega328PB | Forbindes til |
|--------------------|---------------|
| PD4 (D4) | DHT22 #1 data (pull-up 4,7-10 kΩ til 5 V, de fleste moduler har en) |
| PD5 (D5) | DHT22 #2 data |
| PD2 (D2) | Knap "DHT2 til" til GND (intern pull-up) |
| PD3 (D3) | Knap "DHT2 fra" til GND (intern pull-up) |
| PB0 (D8) | Rød LED |
| PB1 (D9) | Grøn LED |
| PB2 (D10) | LED 3 (startværdi - kan flyttes med kommando, fx `B5=1` = boardets egen LED på PB5) |
| PC4 / PC5 (SDA0 / SCL0) | SSD1306-display (I2C-adresse 0x3C) |
| PB3 (TXD1, D11) | CP2102 RXD |
| PB4 (RXD1, D12) | CP2102 TXD |
| GND | CP2102 GND, DHT22 GND |
| PD0 / PD1 | UART0 til mEDBG, så der må ikke tilsluttes andet |

**Baudrate:** 9600, 8N1 på begge UART's (`BAUD` i [include/uart/uart.h](include/uart/uart.h)).

LED 3 kan **ikke** flyttes til: PB0/PB1 (rød/grøn), PB3/PB4 (UART1), PB6/PB7 (clock), PC4/PC5 (display), PC6 (reset), PD0-PD5 (UART0, knapper, DHT22).

## Structure

| Path | Purpose |
|------|---------|
| src/main.c | Hovedløkke: kommandoer, udskrift på display og UART's |
| src/measurement.c | **Timer 1 ISR**: LED-toggle og DHT22-målinger |
| src/dht22.c | DHT22-driver (tidsmåling med Timer 2) |
| src/timer.c | Timer 0 (1 ms), Timer 1 (CTC) og Timer 2 (frit løbende) |
| src/uart.c | Begge UART's via én tabel af register-pointere + ringbuffere |
| src/ringbuffer.c | Byte-ringbuffer (én producent, én forbruger) |
| src/buttons.c | INT0/INT1-knapper med debounce |
| src/led_control.c | LED 3 på vilkårlig port/bit via pointere |
| src/ssd1306.c, src/twi.c | Display og I2C (fra Opgave 4/5, + gradtegn) |
| include | Header-filer og [ProjectDefines.h](include/ProjectDefines.h) med alle pins |
| .vscode\My_Project.mplab.json | MPLAB-projektfilen, må ikke slettes |
| res | Opgavebeskrivelsen som PDF |
