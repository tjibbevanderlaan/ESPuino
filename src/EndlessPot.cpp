#include <Arduino.h>
#include "settings.h"

#include "EndlessPot.h"

#include "AudioPlayer.h"
#include "Log.h"
#include "System.h"

#include <Wire.h>

#if defined(ENDLESS_POT_VOLUME_ENABLE) || defined(ENDLESS_POT_JOG_ENABLE)

// One potentiometer with its two wipers
struct EndlessPot {
	const char *name;
	uint8_t source; // ENDLESS_POT_ADC or ENDLESS_POT_ADS1115
	uint8_t input[2]; // GPIOs or channels of the ADS1115
	void (*onRotation)(const float degrees);
	void (*onLost)(void);
	float wiper[2] = {}; // relative to supply voltage (0...1)
	EndlessPotTracker tracker = {};
	uint8_t invalidCount = 0;
	bool connected = false;
};

constexpr uint8_t maxInvalidCount = 10; // consecutive implausible readings until a potentiometer is considered as not connected

	#ifdef ENDLESS_POT_VOLUME_ENABLE
EndlessPotEncoder gEndlessPotEncoder;

static void EndlessPot_VolumeRotation(const float degrees) {
	gEndlessPotEncoder.addRotation(degrees); // evaluated by RotaryEncoder_Cyclic()
}
	#endif

	#ifdef ENDLESS_POT_JOG_ENABLE
static EndlessPotJog jog({endlessPotJogDeadzone, endlessPotJogMaxDeflection, endlessPotJogMinRate, endlessPotJogMaxRate});
static bool jogOwnsPreview = false; // the preview can also be used by "hold button + turn volume"

static void EndlessPot_JogCancel(void) {
	if (jogOwnsPreview) {
		AudioPlayer_SeekPreviewCancel();
		jogOwnsPreview = false;
	}
}

static void EndlessPot_JogLost(void) {
	EndlessPot_JogCancel();
	jog.reset();
}

static void EndlessPot_JogRotation(const float degrees) {
		#ifdef ENDLESS_POT_JOG_REVERSE
	const EndlessPotJog::Event event = jog.update(-degrees, millis());
		#else
	const EndlessPotJog::Event event = jog.update(degrees, millis());
		#endif
	const int32_t steps = jog.takeSteps();

		#ifdef INCLUDE_ROTARY_IN_CONTROLS_LOCK
	if (System_AreControlsLocked()) {
		EndlessPot_JogCancel();
		return;
	}
		#endif

	switch (event) {
		case EndlessPotJog::Event::Started:
			if (!AudioPlayer_IsSeekPreviewActive()) {
				AudioPlayer_SeekPreviewStart(); // refuses if there's nothing to seek in
				jogOwnsPreview = AudioPlayer_IsSeekPreviewActive();
			}
			break;

		case EndlessPotJog::Event::Released:
			if (jogOwnsPreview) {
				AudioPlayer_SeekPreviewCommit();
				jogOwnsPreview = false;
			}
			break;

		case EndlessPotJog::Event::Aborted:
			Log_Println("Endless pot: jog didn't move for a long time, using its position as neutral", LOGLEVEL_NOTICE);
			EndlessPot_JogCancel();
			break;

		case EndlessPotJog::Event::None:
			break;
	}

	if (steps != 0) {
		System_UpdateActivityTimer();
		if (jogOwnsPreview) {
			AudioPlayer_SeekPreviewAdjust(steps); // ignored if the track has changed in the meantime
		}
	}
}
	#endif

static EndlessPot endlessPots[] = {
	#ifdef ENDLESS_POT_VOLUME_ENABLE
	{"volume", ENDLESS_POT_VOLUME_SOURCE, {ENDLESS_POT_VOLUME_A, ENDLESS_POT_VOLUME_B}, EndlessPot_VolumeRotation,			   nullptr},
	#endif
	#ifdef ENDLESS_POT_JOG_ENABLE
	{	 "jog",	ENDLESS_POT_JOG_SOURCE,		{ENDLESS_POT_JOG_A, ENDLESS_POT_JOG_B},	EndlessPot_JogRotation, EndlessPot_JogLost},
	#endif
};
constexpr uint8_t endlessPotCount = sizeof(endlessPots) / sizeof(endlessPots[0]);

// Evaluates a potentiometer after both of its wipers have been read
static void EndlessPot_Evaluate(EndlessPot &pot) {
	float angle;
	if (EndlessPot_GetAngle(pot.wiper[0], pot.wiper[1], angle)) {
		pot.invalidCount = 0;
		if (!pot.connected) {
			pot.connected = true;
			Log_Printf(LOGLEVEL_NOTICE, "Endless pot: %s detected", pot.name);
		}
		pot.onRotation(pot.tracker.update(angle));
		return;
	}

	if (pot.invalidCount < maxInvalidCount && ++pot.invalidCount == maxInvalidCount) {
		Log_Printf(LOGLEVEL_ERROR, "Endless pot: no plausible signal from %s (%.2f / %.2f), please check the wiring", pot.name, pot.wiper[0], pot.wiper[1]);
		pot.connected = false;
		pot.tracker.reset();
		if (pot.onLost) {
			pot.onLost();
		}
	}
}

// Potentiometers that are directly connected to the ESP32
static void EndlessPot_ReadAdc(void) {
	constexpr uint8_t samples = 8;
	for (EndlessPot &pot : endlessPots) {
		if (pot.source != ENDLESS_POT_ADC) {
			continue;
		}
		for (uint8_t i = 0; i < 2; i++) {
			uint32_t sum = 0;
			for (uint8_t j = 0; j < samples; j++) {
				sum += analogReadMilliVolts(pot.input[i]);
			}
			pot.wiper[i] = sum / (samples * endlessPotSupplyMilliVolts);
		}
		EndlessPot_Evaluate(pot);
	}
}

	#ifdef ENDLESS_POT_ADS_ENABLE
extern TwoWire i2cBusTwo;

constexpr uint8_t adsRegisterConversion = 0x00;
constexpr uint8_t adsRegisterConfig = 0x01;
constexpr float adsFullScaleMilliVolts = 4096.0f;
constexpr uint32_t adsConversionTimeUs = 1500; // 860 samples per second, +/- 10 %
constexpr uint32_t adsRetryIntervalMs = 5000;

static bool EndlessPot_AdsStartConversion(const uint8_t channel) {
	// Start | single-ended channel | +/-4.096 V | single-shot | 860 SPS | comparator disabled
	const uint16_t config = 0x8000 | ((0x4 | channel) << 12) | 0x0200 | 0x0100 | 0x00E0 | 0x0003;
	i2cBusTwo.beginTransmission(endlessPotAdsAddress);
	i2cBusTwo.write(adsRegisterConfig);
	i2cBusTwo.write(static_cast<uint8_t>(config >> 8));
	i2cBusTwo.write(static_cast<uint8_t>(config & 0xFF));
	return i2cBusTwo.endTransmission() == 0;
}

static bool EndlessPot_AdsReadConversion(float &value) {
	i2cBusTwo.beginTransmission(endlessPotAdsAddress);
	i2cBusTwo.write(adsRegisterConversion);
	if (i2cBusTwo.endTransmission() != 0 || i2cBusTwo.requestFrom(endlessPotAdsAddress, static_cast<size_t>(2)) != 2) {
		return false;
	}
	const uint8_t high = i2cBusTwo.read();
	const uint8_t low = i2cBusTwo.read();
	const int16_t raw = static_cast<int16_t>((high << 8) | low);
	value = raw * adsFullScaleMilliVolts / 32768.0f / endlessPotSupplyMilliVolts;
	return true;
}

// Reads one wiper per call. The conversion runs while the main loop does other things, so nothing has to wait for it.
static void EndlessPot_ReadAds(void) {
	static uint8_t current = 0; // potentiometer * 2 + wiper
	static bool converting = false;
	static bool available = true;
	static uint32_t lastErrorMs = 0;
	static uint32_t conversionStartUs = 0;

	if (!available && (millis() - lastErrorMs < adsRetryIntervalMs)) {
		return;
	}

	bool ok = true;
	if (converting) {
		if (micros() - conversionStartUs < adsConversionTimeUs) {
			return;
		}
		converting = false;
		EndlessPot &pot = endlessPots[current / 2];
		ok = EndlessPot_AdsReadConversion(pot.wiper[current % 2]);
		if (ok) {
			if (current % 2 == 1) {
				EndlessPot_Evaluate(pot);
			}
			current = (current + 1) % (endlessPotCount * 2);
		}
	}

	if (ok) {
		while (endlessPots[current / 2].source != ENDLESS_POT_ADS1115) {
			current = (current + 2) % (endlessPotCount * 2);
		}
		ok = EndlessPot_AdsStartConversion(endlessPots[current / 2].input[current % 2]);
		conversionStartUs = micros();
		converting = ok;
	}

	if (ok != available) {
		available = ok;
		if (ok) {
			Log_Println("Endless pot: ADS1115 found", LOGLEVEL_NOTICE);
		} else {
			Log_Printf(LOGLEVEL_ERROR, "Endless pot: ADS1115 doesn't respond at I2C-address 0x%02X", endlessPotAdsAddress);
		}
	}
	if (!ok) {
		current &= ~1; // continue with a complete pair of wipers
		lastErrorMs = millis();
	}
}
	#endif

void EndlessPot_Init(void) {
	for (const EndlessPot &pot : endlessPots) {
		Log_Printf(LOGLEVEL_NOTICE, "Endless pot: %s via %s, inputs %u + %u", pot.name, (pot.source == ENDLESS_POT_ADC) ? "ADC" : "ADS1115", pot.input[0], pot.input[1]);
	}
}

void EndlessPot_Cyclic(void) {
	EndlessPot_ReadAdc();
	#ifdef ENDLESS_POT_ADS_ENABLE
	EndlessPot_ReadAds();
	#endif
}

#else
void EndlessPot_Init(void) {
}
void EndlessPot_Cyclic(void) {
}
#endif
