# DIP switch

An extension of this fork for the ESPuino Complete (rev 5.1): a DIP switch with four positions, each with a function that can be chosen in the web interface. The pins are defined in `src/settings-extensions.h`.

## Functions

Each switch gets a function in the web interface: General -> tab with the buttons and the encoder -> DIP switch. The current positions are shown there as well. A function is active as long as at least one switch it's assigned to is ON, also after a restart.

| Function | While ON |
| --- | --- |
| Night mode | same as the existing night mode: dims the LEDs and, if enabled in the settings, limits the volume. It can't be left with a card or button. A running sleep timer keeps its night mode when the switch is set to OFF. |
| Lock controls | buttons, volume knob and jog are locked. Ejecting a card still pauses playback. |
| Lower maximum volume | limits the volume to the value set below the table. A lower limit (e.g. for headphones) still applies. The volume isn't raised again when the switch is set to OFF. |
| WiFi off | WiFi and with it the web interface are off, and a running web stream stops. OFF brings WiFi back, unless it's disabled in another way. |

Changes take effect about one second after saving. Code can query the positions with `DipSwitch_IsOn(1)` to `DipSwitch_IsOn(4)` and the functions with `DipSwitch_IsActive()`.

## Wiring

One side of each switch goes to its own pin of J4 ("Ext-Conn", the 2x6 socket with 2.54 mm pitch), the other sides are all connected to GND. No resistors are needed: the port expander and the ESP32 have internal pull-ups.

| Switch | J4 pin | Signal |
| --- | --- | --- |
| 1 | 7 | port expander, channel 111 |
| 2 | 8 | port expander, channel 109 |
| 3 | 5 | GPIO 32 |
| 4 | 1 | GPIO 5 |
| common | 11 | GND |

Complete pinout of J4, with pin 1 being the square pad:

| Pin | Signal | Pin | Signal |
| --- | --- | --- | --- |
| **1** | GPIO 5 | 2 | +3V3 |
| 3 | GPIO 0 | 4 | 3.3_EXT |
| **5** | GPIO 32 | 6 | 3.3_EXT |
| **7** | expander 111 | **8** | expander 109 |
| 9 | GND | 10 | **BAT+** |
| **11** | GND | 12 | GND |

- **Pin 10 is the battery's plus pole**, right next to pin 8 and the GND pins. If you plug in a 2x6 pin header, pull out its pin 10 so that nothing can touch it.
- Don't use pin 3 (GPIO 0): if it's connected to GND at power-on, the ESP32 starts in flash mode.
- Solder jumper JP1 has to stay open (as delivered). It connects GPIO 32 to the IRQ line of the RFID reader, which is only needed for LPCD (waking up by applying a card). For the same reason LPCD has to stay disabled in the web interface.
- GPIO 5 and GPIO 32 can't be used for an IR receiver or a hall sensor at the same time.

## Behaviour

- The log shows the positions at boot and after every change: `DIP switch: 1=ON 2=OFF 3=OFF 4=OFF`
- Moving switch 1 or 2 during deep sleep wakes up the ESPuino, like any other change at the port expander.
- A switch 1 or 2 that is ON draws about 0.03 mA through the pull-up of the port expander, also during deep sleep.
