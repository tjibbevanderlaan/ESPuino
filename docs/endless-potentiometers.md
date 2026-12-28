# Endless potentiometers

An extension of this fork for the ESPuino Complete (rev 5.1). All settings are in `src/settings-extensions.h`.

- **Volume knob:** an endless potentiometer instead of the rotary encoder. Everything that works with the encoder (volume, "hold button + turn", controls lock, reversing the direction in the web interface) works with the potentiometer as well.
- **Jog:** a second endless potentiometer behind a spring-loaded knob. Turning it away from its neutral position winds forwards or backwards; the further, the faster. In between the jumps you hear short pieces of the track. It only works during playback and not for web radio.

## Wiring

The potentiometer is the Alpha RV112FF-40B1: two wipers with triangle signals that are 90 degrees apart (see [endless-pots](https://github.com/justaboutdone/endless-pots)). Two of them need four analog inputs, which is what one ADS1115 has. Its address is 0x48, the module's default; the port expander on the board uses 0x20.

| ESPuino J16 ("I2C ext") | Signal | Connect to |
| --- | --- | --- |
| 1 | 3.3_EXT (off during deep sleep) | supply of both potentiometers |
| 2 | SDA | ADS1115 SDA |
| 3 | SCL | ADS1115 SCL |
| 4 | +3V3 (always on) | ADS1115 VDD |
| 5 | GND | ADS1115 GND and GND of both potentiometers |

| ADS1115 | Connect to |
| --- | --- |
| A0 / A1 | wipers of the volume knob |
| A2 / A3 | wipers of the jog |
| ADDR, ALERT | leave open |

Pins of the potentiometer from left to right, looking at the shaft with the pins pointing down:

| Pin | 1st | 2nd | 3rd | 4th |
| --- | --- | --- | --- | --- |
| Datasheet | ② | 1/① | 2 | 3/③ |
| Function | wiper | GND | wiper | supply |

- Supply the ADS1115 with 3.3 V, not with 5 V: the module pulls the I2C lines up to its own supply, and they go straight to the ESP32.
- Some modules have their pins in a different order. Go by the labels, not by the position.
- Swapping the two wipers reverses the direction. That can also be done in the settings.

## Tuning

| Setting | Default | Meaning |
| --- | --- | --- |
| `endlessPotDegreesPerStep` | 15 | volume: degrees per step |
| `endlessPotJogDeadzone` | 8 | jog: deflection in degrees that starts winding |
| `endlessPotJogTravel` | 35 | jog: deflection in degrees at the end stop of the enclosure; maximum speed is reached 3 degrees before it |
| `endlessPotJogMinSpeed` | 2 | jog: speed at the edge of the deadzone |
| `endlessPotJogMaxSpeed` | 60 | jog: speed at full deflection |
| `endlessPotJogCurve` | 2.5 | jog: 1 is linear; the higher, the longer it stays slow |
| `endlessPotJogIntervalMs` | 400 | jog: minimum time between two jumps |
| `ENDLESS_POT_JOG_REVERSE` | off | jog: reverses the direction |

Speeds are multiples of the normal playback speed, so 60 means one minute per second. The defaults result in:

| Deflection | 10° | 15° | 20° | 25° | 32° and more |
| --- | --- | --- | --- | --- | --- |
| Speed | 2x | 5x | 12x | 26x | 60x |

The position of the jog at boot is taken as neutral. If it is held at that moment, this corrects itself once the knob hasn't moved for two minutes.

## Checking

The serial log (115200 baud) should show `Endless pot: volume detected` and `Endless pot: jog detected`. In case of a wiring problem it shows `no plausible signal` with the measured values (0 to 1) or `ADS1115 doesn't respond`.

How to test the calculations on a PC is described at the top of `test/endlesspot/test_logic.cpp`.
