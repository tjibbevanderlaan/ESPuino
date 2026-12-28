// clang-format off
#pragma once

// Own additions of this fork, kept out of the upstream settings-files so that updates merge easily.
// Included at the very end of settings.h. Documentation: docs/endless-potentiometers.md

//################## Endless potentiometers ##########################
// For potentiometers without end stops and with two wipers that are 90 degrees apart (e.g. Alpha RV112FF-40B1).
#define ENDLESS_POT_OFF			0		// not used
#define ENDLESS_POT_ADC			1		// wipers directly connected to two ADC1-GPIOs (32...39)
#define ENDLESS_POT_ADS1115		2		// wipers connected to two channels (0...3) of an ADS1115 on the external I2C-connector

#if (HAL == 6)	// ESPuino complete
	// Volume: replaces the rotary encoder. If set to ENDLESS_POT_OFF, the rotary encoder is used as usual.
	#define ENDLESS_POT_VOLUME_SOURCE	ENDLESS_POT_ADS1115
	#if (ENDLESS_POT_VOLUME_SOURCE == ENDLESS_POT_ADC)
		#define ENDLESS_POT_VOLUME_A	34		// CLK of the rotary encoder's connector
		#define ENDLESS_POT_VOLUME_B	39		// DT of the rotary encoder's connector
	#else
		#define ENDLESS_POT_VOLUME_A	0
		#define ENDLESS_POT_VOLUME_B	1
	#endif

	// Jog: spring-loaded knob that seeks within the track
	#define ENDLESS_POT_JOG_SOURCE		ENDLESS_POT_ADS1115
	#if (ENDLESS_POT_JOG_SOURCE == ENDLESS_POT_ADC)
		#define ENDLESS_POT_JOG_A		34
		#define ENDLESS_POT_JOG_B		39
	#else
		#define ENDLESS_POT_JOG_A		2
		#define ENDLESS_POT_JOG_B		3
	#endif
	//#define ENDLESS_POT_JOG_REVERSE			// Swaps the jog's direction. For the volume use the web interface's option for the rotary encoder.

	// Buttons 4 + 5 are two positions of a DIP switch (settings) instead of push-buttons
	#define DIP_SWITCH_ENABLE
#endif

constexpr uint8_t endlessPotAdsAddress = 0x48;			// I2C-address of the ADS1115 (0x48 if ADDR is connected to GND)
constexpr float endlessPotSupplyMilliVolts = 3300.0f;	// Supply voltage of the potentiometers
constexpr float endlessPotDegreesPerStep = 15.0f;		// Volume: rotation per step (15 => 24 steps per turn)
constexpr float endlessPotJogDeadzone = 8.0f;			// Jog: deflection in degrees that starts seeking
constexpr float endlessPotJogMaxDeflection = 45.0f;		// Jog: deflection in degrees at the end stop
constexpr float endlessPotJogMinRate = 2.0f;			// Jog: steps per second right behind the deadzone
constexpr float endlessPotJogMaxRate = 12.0f;			// Jog: steps per second at the end stop

// Nothing to be changed from here on
#if defined(ENDLESS_POT_VOLUME_SOURCE) && (ENDLESS_POT_VOLUME_SOURCE != ENDLESS_POT_OFF) && defined(USEROTARY_ENABLE)
	#define ENDLESS_POT_VOLUME_ENABLE
#endif
#if defined(ENDLESS_POT_JOG_SOURCE) && (ENDLESS_POT_JOG_SOURCE != ENDLESS_POT_OFF)
	#define ENDLESS_POT_JOG_ENABLE
#endif
#if (defined(ENDLESS_POT_VOLUME_ENABLE) && (ENDLESS_POT_VOLUME_SOURCE == ENDLESS_POT_ADS1115)) || (defined(ENDLESS_POT_JOG_ENABLE) && (ENDLESS_POT_JOG_SOURCE == ENDLESS_POT_ADS1115))
	#define ENDLESS_POT_ADS_ENABLE
#endif
#if defined(ENDLESS_POT_JOG_ENABLE) && (ENDLESS_POT_JOG_SOURCE == ENDLESS_POT_ADC) && defined(USEROTARY_ENABLE) && (ENDLESS_POT_VOLUME_SOURCE != ENDLESS_POT_ADS1115)
	#if (ENDLESS_POT_JOG_A == 34) || (ENDLESS_POT_JOG_B == 39)
		#error "The jog can't share GPIO 34/39 with the volume control"
	#endif
#endif

#ifdef DIP_SWITCH_ENABLE
	// Taken away from Button.cpp: a switch that is left on would look like a button that is held forever
	#undef BUTTON_4
	#undef BUTTON_5
	#define BUTTON_4		99
	#define BUTTON_5		99
	#define DIP_SWITCH_1	103		// Connector "Btn_4"
	#define DIP_SWITCH_2	104		// Connector "Btn_5"
#endif
