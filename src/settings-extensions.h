// clang-format off
#pragma once

// Own additions of this fork, kept out of the upstream settings-files so that updates merge easily.
// Included at the very end of settings.h. Documentation: docs/endless-potentiometers.md, docs/card-switch.md

//################## Endless potentiometers ##########################
// For potentiometers without end stops and with two wipers that are 90 degrees apart (e.g. Alpha RV112FF-40B1).
// Their wipers are connected to an ADS1115 (channels 0...3 = A0...A3) on the external I2C-connector.
#if (HAL == 6)	// ESPuino complete
	// Volume: replaces the rotary encoder. Comment out both lines to use a rotary encoder as usual.
	#define ENDLESS_POT_VOLUME_A	0
	#define ENDLESS_POT_VOLUME_B	1

	// Jog: spring-loaded knob that winds within the track. Comment out both lines if there's none.
	#define ENDLESS_POT_JOG_A		2
	#define ENDLESS_POT_JOG_B		3
	//#define ENDLESS_POT_JOG_REVERSE			// Swaps the jog's direction. For the volume use the web interface's option for the rotary encoder.
#endif

constexpr uint8_t endlessPotAdsAddress = 0x48;			// I2C-address of the ADS1115
constexpr float endlessPotSupplyMilliVolts = 3300.0f;	// Supply voltage of the potentiometers
constexpr float endlessPotDegreesPerStep = 15.0f;		// Volume: rotation per step (15 => 24 steps per turn)

// Winding speed of the jog, as a multiple of the normal playback speed:
// minSpeed + (maxSpeed - minSpeed) * (deflection ^ curve), with deflection = 0 (edge of the deadzone) ... 1 (full)
constexpr float endlessPotJogDeadzone = 8.0f;			// Deflection in degrees that starts winding
constexpr float endlessPotJogTravel = 35.0f;			// Deflection in degrees at the end stop, as given by the enclosure
constexpr float endlessPotJogFullDeflection = endlessPotJogTravel - 3.0f;	// Maximum speed: a bit before the end stop, so that it's always reached
constexpr float endlessPotJogMinSpeed = 2.0f;			// Speed at the edge of the deadzone
constexpr float endlessPotJogMaxSpeed = 60.0f;			// Speed at full deflection (60 => one minute per second)
constexpr float endlessPotJogCurve = 2.5f;				// 1 = linear; the higher, the longer it stays slow
constexpr uint32_t endlessPotJogIntervalMs = 400;		// Minimum time between two jumps; a short piece is played in between

#if defined(ENDLESS_POT_VOLUME_A) && defined(ENDLESS_POT_VOLUME_B) && defined(USEROTARY_ENABLE)
	#define ENDLESS_POT_VOLUME_ENABLE
#endif
#if defined(ENDLESS_POT_JOG_A) && defined(ENDLESS_POT_JOG_B)
	#define ENDLESS_POT_JOG_ENABLE
#endif

//################## Card switch ##########################
// Switch in the card slot that is closed as long as a card is inserted. The RFID-reader (PN5180 only) starts reading
// when the switch closes, and playback pauses as soon as it opens. Comment out CARD_SWITCH if there's none.
#if (HAL == 6)	// ESPuino complete
	#define CARD_SWITCH				103		// Connector J8 (button 4), which is no longer available as a button then
#endif

constexpr bool cardSwitchInsertedLevel = false;			// Level with a card inserted: false = connected to GND, true = open
constexpr uint32_t cardSwitchDebounceMs = 30;			// Time the switch has to be stable

#ifdef CARD_SWITCH
	#define CARD_SWITCH_ENABLE
	#if (BUTTON_4 == CARD_SWITCH)
		#undef BUTTON_4
		#define BUTTON_4			99		// not a button anymore
	#endif
#endif
