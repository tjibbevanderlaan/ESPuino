#pragma once

#include <ArduinoJson.h>
#include <stdint.h>

constexpr uint8_t dipSwitchCount = 4;

// Functions that can be assigned to a switch in the web interface. A function is active as long as at least
// one switch it's assigned to is ON. The values are stored in NVS and used by the web interface: don't change them.
enum class DipSwitchFunction : uint8_t {
	None = 0,
	Nightmode = 1,
	LockControls = 2,
	LimitVolume = 3,
	WifiOff = 4,
	Count
};

void DipSwitch_Init(void); // Call after System_Init() and Port_Init(). Positions and functions are available right afterwards.
void DipSwitch_Cyclic(void);
bool DipSwitch_IsOn(const uint8_t number); // number: 1...4, as printed on the switch
bool DipSwitch_IsActive(const DipSwitchFunction function);
uint8_t DipSwitch_GetVolumeLimit(void); // Only relevant if DipSwitchFunction::LimitVolume is active

void DipSwitch_SettingsToJson(JsonObject obj); // Current settings and positions
void DipSwitch_DefaultsToJson(JsonObject obj);
bool DipSwitch_SaveSettings(JsonObject obj);
