#include <Arduino.h>
#include "settings.h"

#include "DipSwitch.h"

#include "Log.h"
#include "Port.h"

#ifdef DIP_SWITCH_ENABLE

constexpr uint32_t dipSwitchDebounceMs = 200;

struct DipSwitch {
	uint8_t channel;
	bool on = false;
	bool known = false;
	bool lastReading = false;
	uint32_t lastChangeMs = 0;
};

static DipSwitch dipSwitches[dipSwitchCount] = {{DIP_SWITCH_1}, {DIP_SWITCH_2}};

// The port-expander itself is read by Button_Cyclic(). Its very first readout isn't reliable (all inputs
// look like being connected to GND), which is covered by the debounce.
void DipSwitch_Cyclic(void) {
	const uint32_t now = millis();
	for (uint8_t i = 0; i < dipSwitchCount; i++) {
		DipSwitch &dip = dipSwitches[i];
		const bool reading = !Port_Read(dip.channel); // connects to GND if switched on
		if (reading != dip.lastReading || dip.lastChangeMs == 0) {
			dip.lastReading = reading;
			dip.lastChangeMs = now;
			continue;
		}
		if ((!dip.known || reading != dip.on) && (now - dip.lastChangeMs >= dipSwitchDebounceMs)) {
			dip.on = reading;
			dip.known = true;
			Log_Printf(LOGLEVEL_NOTICE, "DIP switch %u: %s", i + 1, reading ? "ON" : "OFF");
		}
	}
}

bool DipSwitch_IsOn(const uint8_t index) {
	return (index < dipSwitchCount) && dipSwitches[index].on;
}

#else
void DipSwitch_Cyclic(void) {
}
bool DipSwitch_IsOn(const uint8_t) {
	return false;
}
#endif
