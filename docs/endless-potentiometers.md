# Endless potentiometers and DIP switch

An extension of this fork for the ESPuino Complete (rev 5.1). All settings are in `src/settings-extensions.h`.

- **Volume knob:** an endless potentiometer instead of the rotary encoder. Everything that works with the encoder (volume, "hold button + turn", controls lock, reversing the direction in the web interface) works with the potentiometer as well.
- **Jog:** a second endless potentiometer behind a spring-loaded knob. Turning it away from its neutral position seeks within the track; the further, the faster. The LEDs show the target and playback jumps there once the knob is released. The jog does nothing for web radio.
- **DIP switch:** the connectors Btn_4 and Btn_5 are read as switches instead of push-buttons.

## Potentiometer

This is made for the Alpha RV112FF-40B1: two wipers with triangle signals that are 90 degrees apart (see [endless-pots](https://github.com/justaboutdone/endless-pots)). So each potentiometer needs two analog inputs.

Pins from left to right, looking at the shaft with the pins pointing down:

| Pin | 1st | 2nd | 3rd | 4th |
| --- | --- | --- | --- | --- |
| Datasheet | ② | 1/① | 2 | 3/③ |
| Function | wiper | GND | wiper | supply |

It does not matter which of the two outer connections of the resistor gets GND and which gets supply. Swapping the two wipers reverses the direction.

## Wiring with an ADS1115 (default)

The ADS1115 is connected to J16 ("I2C ext"). Its address is 0x48 (ADDR to GND); the port expander on the board uses 0x20.

| J16 | Signal | Connect to |
| --- | --- | --- |
| 1 | 3.3_EXT (off during deep sleep) | supply of both potentiometers |
| 2 | SDA | ADS1115 SDA |
| 3 | SCL | ADS1115 SCL |
| 4 | +3V3 (always on) | ADS1115 VDD |
| 5 | GND | ADS1115 GND, ADS1115 ADDR and GND of both potentiometers |

| ADS1115 | Connect to |
| --- | --- |
| A0 / A1 | wipers of the volume knob |
| A2 / A3 | wipers of the jog |

Supply the ADS1115 with 3.3 V, not with 5 V: the I2C lines go straight to the ESP32.

## One potentiometer on the rotary encoder connector (alternative)

Set `ENDLESS_POT_VOLUME_SOURCE` to `ENDLESS_POT_ADC`. The wipers then go to J12 pin 1 (DT, GPIO39) and pin 2 (CLK, GPIO34), GND to pin 5.

- Preferably take the supply from 3.3_EXT (J16 pin 1). Pin 4 of J12 is +3V3, which stays on during deep sleep, so the potentiometer would keep drawing current from the battery.
- Only one potentiometer fits: of the ADC pins that can be used along with WiFi, only GPIO32 is left (J4 pin 5). Set the jog to `ENDLESS_POT_OFF` or leave it on the ADS1115.
- The ESP32's ADC is noisier and less linear than the ADS1115. A 100 nF capacitor between each wiper and GND helps.

## Tuning

| Setting | Default | Meaning |
| --- | --- | --- |
| `endlessPotDegreesPerStep` | 15 | degrees per volume step |
| `endlessPotJogDeadzone` | 8 | deflection in degrees that starts the jog |
| `endlessPotJogMaxDeflection` | 45 | deflection in degrees at the end stop |
| `endlessPotJogMinRate` / `endlessPotJogMaxRate` | 2 / 12 | steps per second just outside the neutral position / at the end stop |
| `ENDLESS_POT_JOG_REVERSE` | off | reverses the direction of the jog |

How far one jog step seeks is set in the web interface, in the seek preview settings of the rotary encoder (default: 40 steps for a whole track).

The position of the jog at boot is taken as neutral. If it is held at that moment, this corrects itself once the knob hasn't moved for 30 seconds.

## DIP switch

Connect the switches between the two pins of Btn_4 (DIP 1) and Btn_5 (DIP 2). Their state is printed to the serial log. In the code it is available as `DipSwitch_IsOn(0)` and `DipSwitch_IsOn(1)`. No function is assigned to them yet.

Don't assign a "hold + turn" action to buttons 4 and 5 in the web interface: the firmware would take them as permanently held.

## Checking

The serial log (115200 baud) should show `Endless pot: volume detected` and `Endless pot: jog detected`. In case of a wiring problem it shows `no plausible signal` with the measured values (0 to 1) or `ADS1115 doesn't respond`.

How to test the calculations on a PC is described at the top of `test/endlesspot/test_logic.cpp`.
