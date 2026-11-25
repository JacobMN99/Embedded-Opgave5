
# My_Project

Embedded C-projekt til **ATmega328PB** (16 MHz), bygget med XC8 i MPLAB for VS Code og debugget via mEDBG.

Opgavebeskrivelsen ligger i [res/Embedded Opgave 5.pdf](res/Embedded%20Opgave%205.pdf).

## Hvad programmet gør

| Krav | Løsning |
|------|---------|
| 1. Ringbuffer på én UART | Data modtages på **UART1 (CP2102)** i `ISR(USART1_RX_vect)` og lægges i en ringbuffer på 64 byte (`ringbuffer.c`). |
| 2. Opstart med `:` og `;` | Ved `:` sendes `:Thor:` på **UART0 (mEDBG)**. Ved `;` startes ringbuffer-testen. |
| 3-4. Tal 0-255 sendes retur | Hovedløkken tager bytes fra halen, indtil hovedet nås, og sender dem retur på UART0. |
| 5. `_` = mistet synkronisering | Tilbage til starttilstanden. Bytes, der ikke er sendt endnu, smides væk. |
| 6. Buffer overrun | Er bufferen fuld, smides den nye byte væk og rapporteres som `;n;` på UART0. |
| 7. `-` = overrun modtaget | Tilbage til starttilstanden, som ved `_`. |
| 8-12. Display + knap | Knap på PD2 (INT0). Nedadgående og opadgående flanker tælles hver for sig, og LED'en på PB0 toggler ved hvert tryk. Prel inden for 30 ms ignoreres. |
| 13-14. Timer hvert sekund | Timer 1 toggler LED'en på PB2 og opdaterer tid, seneste bytes og statistik i displayet. |
| 15. Seneste 5 bytes | Vises som `000 001 002 003 004` og opdateres hvert sekund. |
| 16. Fast tekst | `EMBEDDED STYRER !!!` på nederste linje, som på figur 5 i opgaven. |
| 17. Eget tiltag | Antal minutter gemmes i EEPROM med wear-leveling over 16 pladser og kontrolværdi. Tiden fortsætter efter genstart. Linje 5-7 viser testens tilstand, modtagne bytes, max. fyld i bufferen, antal overruns og sync-fejl. |

### Kontroltegn midt i data

Mens testen kører, er `_`, `-`, `:` og `;` også gyldige databytes (fx `_` = 95). En byte tolkes derfor kun som kontroltegn, hvis den **ikke** er det næste forventede tal i rækken.

### Display

```
# DOWN INT: 3
# UP INT: 3
TIME: 1234 S
045 046 047 048 049
RB: KOERER
RX:12345 MAX:12
OVR:0 SYNC:0
EMBEDDED STYRER !!!
```

## Tilslutning

| Ben på ATmega328PB | Forbindes til |
|--------------------|---------------|
| PD2 (D2) | Trykknap til GND (intern pull-up er slået til) |
| PC4 / PC5 (SDA0 / SCL0) | SSD1306-display via Kramer-printet (I2C-adresse 0x3C) |
| PB3 (TXD1, D11) | CP2102 RXD |
| PB4 (RXD1, D12) | CP2102 TXD |
| GND | CP2102 GND |
| PB0 (D8) | LED, toggler ved tryk på knappen |
| PB2 (D10) | LED, toggler hvert sekund |
| PD0 / PD1 | UART0 til mEDBG, så der må ikke tilsluttes andet |

I PC-programmet (Dual UART Buffer Overrun Tester) vælges:

- **TX Port:** CP2102's COM-port (programmet sender tallene hertil)
- **RX Port:** mEDBG's COM-port (navn, ekko og overrun-rapporter kommer herfra)
- **Baudrate:** 9600. Den er sat med `BAUD` i [include/uart/uart.h](include/uart/uart.h). 38400 og 76800 giver også kun 0,2 % fejl ved 16 MHz, men 115200 giver 2,1 % og er for upræcis.

Bemærk: når der programmeres med mEDBG, slettes EEPROM normalt også (chip erase), så den gemte tid starter forfra efter en ny upload.

## Structure

| Path                          | Purpose                                                                                                                             |
|-------------------------------|-------------------------------------------------------------------------------------------------------------------------------------|
| src                           | C source files (.c): main.c and modules (ringbuffer, buffer_protocol, runtime_storage, external_interrupt, timer, uart, twi, ssd1306) |
| include                       | Header files (.h): module interfaces and project-wide defines (ProjectDefines.h). Added as include directory.                       |
| _build                        | The [CMake build tree](https://cmake.org/cmake/help/latest/manual/cmake.1.html#introduction-to-cmake-buildsystems), can be deleted. |
| cmake                         | Generated [CMake](https://cmake.org/) files. May be deleted if user.cmake has not been added                                        |
| .vscode                       | See [VSCode](https://code.visualstudio.com/docs/getstarted/settings)                                                                |
| .vscode\settings.json         | Workspace specific settings                                                                                                         |
| .vscode\My_Project.mplab.json | The MPLAB project file, should not be deleted                                                                                       |
| out                           | Final build artifacts                                                                                                               |
| res                           | Ressourcer, bl.a. opgavebeskrivelsen som PDF                                                                                        |
