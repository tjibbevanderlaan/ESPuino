#include <Arduino.h>
#include "settings.h"

#include "DipSwitch.h"

#include "Log.h"
#include "Port.h"

#ifdef DIP_SWITCH_ENABLE
constexpr uint8_t dipSwitchPins[dipSwitchCount] = {DIP_SWITCH_1, DIP_SWITCH_2, DIP_SWITCH_3, DIP_SWITCH_4};
constexpr uint32_t dipSwitchDebounceMs = 100;

static uint8_t dipSwitchState = 0; // bit 0 = switch 1; 1 = ON

static uint8_t DipSwitch_Read(void) {
	uint8_t state = 0;
	for (uint8_t i = 0; i < dipSwitchCount; i++) {
		if (!Port_Read(dipSwitchPins[i])) { // ON connects the pin to GND
			state |= 1 << i;
		}
	}
	return state;
}

static void DipSwitch_Log(void) {
	Log_Printf(LOGLEVEL_NOTICE, "DIP switch: 1=%s 2=%s 3=%s 4=%s",
		DipSwitch_IsOn(1) ? "ON" : "OFF", DipSwitch_IsOn(2) ? "ON" : "OFF",
		DipSwitch_IsOn(3) ? "ON" : "OFF", DipSwitch_IsOn(4) ? "ON" : "OFF");
}

void DipSwitch_Init(void) {
	for (const uint8_t pin : dipSwitchPins) {
		if (pin <= MAX_GPIO) {
			pinMode(pin, INPUT_PULLUP);
		}
	}
	Port_Cyclic(); // Port_Init() reads the expander only once, but its debouncing needs a second read to deliver valid states
	delay(1); // lets the internal pull-ups settle
	dipSwitchState = DipSwitch_Read();
	DipSwitch_Log();
}

void DipSwitch_Cyclic(void) {
	static uint8_t candidate = dipSwitchState;
	static uint32_t candidateSince = 0;

	const uint8_t state = DipSwitch_Read();
	if (state != candidate) {
		candidate = state;
		candidateSince = millis();
	} else if (candidate != dipSwitchState && millis() - candidateSince >= dipSwitchDebounceMs) {
		dipSwitchState = candidate;
		DipSwitch_Log();
	}
}

bool DipSwitch_IsOn(const uint8_t number) {
	return number >= 1 && number <= dipSwitchCount && (dipSwitchState & (1 << (number - 1)));
}

#else
void DipSwitch_Init(void) {
}

void DipSwitch_Cyclic(void) {
}

bool DipSwitch_IsOn(const uint8_t) {
	return false;
}
#endif
