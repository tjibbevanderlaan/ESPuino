#pragma once

#include <cstdint>

void CardSwitch_Cyclic(void);

// Number of the current insertion (1, 2, 3...), or 0 if no card is inserted. The number makes sure that the
// RFID task also notices a card that was taken out and put back in while it was busy.
uint32_t CardSwitch_GetInsertion(void);
