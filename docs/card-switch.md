# Card switch

An extension of this fork for the ESPuino Complete (rev 5.1) with a PN5180: a switch in the card slot tells whether a card is inserted. All settings are in `src/settings-extensions.h`.

- **Card inserted:** the RFID reader starts reading. Once the card has been read, the reader switches its RF field off until the next card.
- **Card ejected:** playback pauses immediately (after 30 ms of debouncing), also if the controls are locked.
- **Same card inserted again:** playback resumes where it was. If the playlist had ended, it starts again. Another card starts its own playlist. After deep sleep or a restart, only the audiobook modes remember their position.

Without the switch, the option "pause if RFID tag is removed" in the web interface does something similar, but the reader needs at least half a second to notice that the card is gone. With the switch this option is always active and its setting in the web interface has no effect, nor has "don't accept same RFID twice".

Playback that was started from the web interface isn't affected as long as no card is ejected. After ejecting a card, the play button still resumes its playlist.

## Wiring

Connect the switch to J8 (button 4), between its two pins. It has to be closed while a card is inserted: that's the normally open contact (NO) if the card presses the switch, or the normally closed contact (NC) if the card releases it. If it can only be wired the other way round, set `cardSwitchInsertedLevel` to `true`.

Button 4 is no longer available as a button. Button 5 isn't used.

**Without a switch connected, no card is read.** Comment out `CARD_SWITCH` to use the firmware without it.

## Deep sleep

The switch is connected to the port expander, so both inserting and ejecting a card wake ESPuino up. That's why low power card detection (LPCD) of the PN5180 isn't needed. If it is woken up by ejecting a card, it goes back to sleep after the configured time of inactivity.

## Checking

The serial log (115200 baud) shows `Card switch: card inserted` and `Card switch: card ejected`. If they are swapped, change `cardSwitchInsertedLevel`.

How to test the logic on a PC is described at the top of `test/cardswitch/test_logic.cpp`.
