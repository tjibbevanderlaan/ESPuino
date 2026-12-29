#include <Arduino.h>
#include "settings.h"

#include "DipSwitch.h"

#include "AudioPlayer.h"
#include "Log.h"
#include "Port.h"
#include "System.h"
#include "Wlan.h"

#include <atomic>

#ifdef DIP_SWITCH_ENABLE
constexpr uint8_t dipSwitchPins[dipSwitchCount] = {DIP_SWITCH_1, DIP_SWITCH_2, DIP_SWITCH_3, DIP_SWITCH_4};
constexpr const char *dipSwitchNvsKeys[dipSwitchCount] = {"dipFunction1", "dipFunction2", "dipFunction3", "dipFunction4"};
constexpr const char *dipSwitchNvsVolumeLimit = "dipVolumeLimit";
constexpr uint8_t dipSwitchDefaultVolumeLimit = 10;
constexpr uint32_t dipSwitchDebounceMs = 100;
constexpr uint32_t dipSwitchApplyDelayMs = 1000; // "WiFi off" would otherwise cut off the answer to the browser that saved it

// Atomics: written by the webserver's task or the main loop, read by both
static std::atomic<uint8_t> dipSwitchState = 0; // bit 0 = switch 1; 1 = ON
static std::atomic<uint8_t> dipSwitchFunctions[dipSwitchCount] = {};
static std::atomic<uint8_t> dipSwitchVolumeLimit = dipSwitchDefaultVolumeLimit;
static std::atomic<uint8_t> dipSwitchActive = 0; // one bit per DipSwitchFunction
static std::atomic<uint32_t> dipSwitchSavedAt = 0;
static std::atomic<bool> dipSwitchSaved = false;

static uint8_t DipSwitch_Read(void) {
	uint8_t state = 0;
	for (uint8_t i = 0; i < dipSwitchCount; i++) {
		if (!Port_Read(dipSwitchPins[i])) { // ON connects the pin to GND
			state |= 1 << i;
		}
	}
	return state;
}

static constexpr uint8_t DipSwitch_Mask(const DipSwitchFunction function) {
	return 1 << static_cast<uint8_t>(function);
}

static uint8_t DipSwitch_GetWantedFunctions(void) {
	uint8_t functions = 0;
	for (uint8_t i = 0; i < dipSwitchCount; i++) {
		if (DipSwitch_IsOn(i + 1)) {
			functions |= 1 << dipSwitchFunctions[i].load();
		}
	}
	return functions & ~DipSwitch_Mask(DipSwitchFunction::None);
}

static void DipSwitch_Log(void) {
	Log_Printf(LOGLEVEL_NOTICE, "DIP switch: 1=%s 2=%s 3=%s 4=%s",
		DipSwitch_IsOn(1) ? "ON" : "OFF", DipSwitch_IsOn(2) ? "ON" : "OFF",
		DipSwitch_IsOn(3) ? "ON" : "OFF", DipSwitch_IsOn(4) ? "ON" : "OFF");
}

void DipSwitch_Init(void) {
	for (uint8_t i = 0; i < dipSwitchCount; i++) {
		const uint8_t function = gPrefsSettings.getUChar(dipSwitchNvsKeys[i], 0);
		dipSwitchFunctions[i] = (function < static_cast<uint8_t>(DipSwitchFunction::Count)) ? function : 0;
		if (dipSwitchPins[i] <= MAX_GPIO) {
			pinMode(dipSwitchPins[i], INPUT_PULLUP);
		}
	}
	dipSwitchVolumeLimit = gPrefsSettings.getUChar(dipSwitchNvsVolumeLimit, dipSwitchDefaultVolumeLimit);

	Port_Cyclic(); // Port_Init() reads the expander only once, but its debouncing needs a second read to deliver valid states
	delay(1); // lets the internal pull-ups settle
	dipSwitchState = DipSwitch_Read();
	dipSwitchActive = DipSwitch_GetWantedFunctions(); // already now, so that WiFi isn't even started if it's switched off
	DipSwitch_Log();
}

static void DipSwitch_ReadCyclic(void) {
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

void DipSwitch_Cyclic(void) {
	DipSwitch_ReadCyclic();

	if (dipSwitchSaved) {
		if (millis() - dipSwitchSavedAt < dipSwitchApplyDelayMs) {
			return;
		}
		dipSwitchSaved = false;
	}

	const uint8_t wanted = DipSwitch_GetWantedFunctions();
	const uint8_t changed = wanted ^ dipSwitchActive.exchange(wanted);

	if (changed & DipSwitch_Mask(DipSwitchFunction::WifiOff)) {
		Wlan_ApplyEnabled();
	}

	// Night mode and volume can also be changed by cards, buttons, the web interface... So they're checked all the time.
	if (DipSwitch_IsActive(DipSwitchFunction::Nightmode)) {
		System_SetNightmode(true); // does nothing if it's already enabled
	} else if ((changed & DipSwitch_Mask(DipSwitchFunction::Nightmode)) && !System_IsSleepTimerEnabled()) {
		System_SetNightmode(false); // a running sleep timer keeps its night mode
	}
	if (DipSwitch_IsActive(DipSwitchFunction::LimitVolume) && AudioPlayer_GetCurrentVolume() > AudioPlayer_GetMaxVolume()) {
		AudioPlayer_SetVolume(AudioPlayer_GetMaxVolume());
	}
	// LockControls is evaluated by System_AreControlsLocked()
}

bool DipSwitch_IsOn(const uint8_t number) {
	return number >= 1 && number <= dipSwitchCount && (dipSwitchState & (1 << (number - 1)));
}

bool DipSwitch_IsActive(const DipSwitchFunction function) {
	return dipSwitchActive & DipSwitch_Mask(function);
}

uint8_t DipSwitch_GetVolumeLimit(void) {
	return dipSwitchVolumeLimit;
}

void DipSwitch_SettingsToJson(JsonObject obj) {
	JsonArray functions = obj["functions"].to<JsonArray>();
	JsonArray positions = obj["positions"].to<JsonArray>();
	for (uint8_t i = 0; i < dipSwitchCount; i++) {
		functions.add(dipSwitchFunctions[i].load());
		positions.add(DipSwitch_IsOn(i + 1));
	}
	obj["volumeLimit"].set(dipSwitchVolumeLimit.load());
}

void DipSwitch_DefaultsToJson(JsonObject obj) {
	JsonArray functions = obj["functions"].to<JsonArray>();
	for (uint8_t i = 0; i < dipSwitchCount; i++) {
		functions.add(static_cast<uint8_t>(DipSwitchFunction::None));
	}
	obj["volumeLimit"].set(dipSwitchDefaultVolumeLimit);
}

bool DipSwitch_SaveSettings(JsonObject obj) {
	const JsonArray functions = obj["functions"];
	if (functions.size() != dipSwitchCount || !obj["volumeLimit"].is<uint8_t>()) {
		return false;
	}
	for (JsonVariant function : functions) {
		if (!function.is<uint8_t>() || function.as<uint8_t>() >= static_cast<uint8_t>(DipSwitchFunction::Count)) {
			return false;
		}
	}
	const uint8_t volumeLimit = obj["volumeLimit"].as<uint8_t>();
	if (volumeLimit < 1 || volumeLimit > AUDIOPLAYER_VOLUME_MAX) {
		return false;
	}

	dipSwitchSavedAt = millis();
	dipSwitchSaved = true;
	bool success = gPrefsSettings.putUChar(dipSwitchNvsVolumeLimit, volumeLimit) != 0;
	dipSwitchVolumeLimit = volumeLimit;
	for (uint8_t i = 0; i < dipSwitchCount; i++) {
		const uint8_t function = functions[i].as<uint8_t>();
		success = (gPrefsSettings.putUChar(dipSwitchNvsKeys[i], function) != 0) && success;
		dipSwitchFunctions[i] = function;
	}
	return success;
}

#else
void DipSwitch_Init(void) {
}

void DipSwitch_Cyclic(void) {
}

bool DipSwitch_IsOn(const uint8_t) {
	return false;
}

bool DipSwitch_IsActive(const DipSwitchFunction) {
	return false;
}

uint8_t DipSwitch_GetVolumeLimit(void) {
	return AUDIOPLAYER_VOLUME_MAX;
}

void DipSwitch_SettingsToJson(JsonObject) {
}

void DipSwitch_DefaultsToJson(JsonObject) {
}

bool DipSwitch_SaveSettings(JsonObject) {
	return true;
}
#endif
