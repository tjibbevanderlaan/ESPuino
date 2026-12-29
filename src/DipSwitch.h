#pragma once

#include <stdint.h>

constexpr uint8_t dipSwitchCount = 4;

void DipSwitch_Init(void); // Call after Port_Init(). The positions are available right afterwards.
void DipSwitch_Cyclic(void);
bool DipSwitch_IsOn(const uint8_t number); // number: 1...4, as printed on the switch
