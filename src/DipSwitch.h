#pragma once

constexpr uint8_t dipSwitchCount = 2;

void DipSwitch_Cyclic(void);
// index: 0...dipSwitchCount - 1. Returns false until the state is known (about 200 ms after boot).
bool DipSwitch_IsOn(const uint8_t index);
