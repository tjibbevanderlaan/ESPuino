#pragma once

#include "EndlessPotLogic.h"

void EndlessPot_Init(void);
void EndlessPot_Cyclic(void);

#ifdef ENDLESS_POT_VOLUME_ENABLE
// Drop-in replacement for the parts of ESP32Encoder that are used by RotaryEncoder.cpp. This way everything
// that works with a rotary encoder (volume, "hold button + turn", controls lock) also works with the potentiometer.
class EndlessPotEncoder {
public:
	bool isAttached() const {
		return false; // nothing to detach
	}
	void detach() { }
	// The pins only tell the direction: they are swapped if "reverse" is enabled in the web interface
	void attachHalfQuad(const int a, const int) {
		reverse = (a == ROTARYENCODER_DT);
	}
	int64_t getCount() const {
		return stepper.getSteps() * 2; // a rotary encoder delivers two counts per detent
	}
	void clearCount() {
		stepper.clearSteps();
	}
	void addRotation(const float degrees) {
		stepper.add(reverse ? -degrees : degrees);
	}

private:
	EndlessPotStepper stepper {endlessPotDegreesPerStep};
	bool reverse = false;
};

extern EndlessPotEncoder gEndlessPotEncoder;
#endif
