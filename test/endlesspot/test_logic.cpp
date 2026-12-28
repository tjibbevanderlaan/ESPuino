// Tests the hardware-independent part of the endless potentiometer support on a PC:
//   g++ -std=c++17 -Wall -Wextra -Isrc test/endlesspot/test_logic.cpp -o /tmp/test_logic && /tmp/test_logic
#include "EndlessPotLogic.h"

#include <cstdio>
#include <cstdlib>

static int failures = 0;
#define CHECK(condition)                                          \
	do {                                                          \
		if (!(condition)) {                                       \
			printf("FAILED line %d: %s\n", __LINE__, #condition); \
			failures++;                                           \
		}                                                         \
	} while (0)

// Wiper voltage according to the taper in the datasheet of the Alpha RV112FF-40B1, including its flat tops
static float taper(float degrees) {
	degrees = std::fmod(std::fmod(degrees, 360.0f) + 360.0f, 360.0f);
	const float value = (degrees < 180.0f) ? degrees / 180.0f : 2.0f - degrees / 180.0f;
	return std::clamp((value - 0.02f) / 0.96f, 0.0f, 1.0f);
}

static bool angleAt(const float degrees, float &angle, const float noise = 0.0f) {
	auto wiper = [&](const float d) {
		return std::clamp(taper(d) + noise * (rand() / (RAND_MAX / 2.0f) - 1.0f), 0.0f, 1.0f);
	};
	const float a = wiper(degrees + 90.0f);
	const float b = wiper(degrees);
	return EndlessPot_GetAngle(a, b, angle);
}

static void testAngle() {
	float previous = 0.0f;
	for (int i = 0; i <= 3600; i++) {
		float angle = 0.0f;
		CHECK(angleAt(i / 10.0f, angle));
		CHECK(angle >= 0.0f && angle <= 360.0f);
		if (i) {
			float delta = angle - previous;
			delta += (delta < -180.0f) ? 360.0f : (delta > 180.0f) ? -360.0f
																   : 0.0f;
			CHECK(delta >= -0.001f && delta < 0.25f); // steady and without jumps, also from 360 to 0
		}
		previous = angle;
	}
	float angle;
	CHECK(!EndlessPot_GetAngle(0.0f, 0.0f, angle)); // not connected / no supply
	CHECK(!EndlessPot_GetAngle(1.0f, 1.0f, angle));
	CHECK(!EndlessPot_GetAngle(0.17f, 0.17f, angle)); // open inputs
	CHECK(!EndlessPot_GetAngle(0.5f, 0.5f, angle));
	CHECK(!EndlessPot_GetAngle(NAN, 0.5f, angle));
}

// Turns the volume knob and returns the number of steps
static int turn(const float from, const float to, const float perSample, const float noise) {
	EndlessPotTracker tracker;
	EndlessPotStepper stepper(15.0f);
	int steps = 0;
	const int samples = std::abs(to - from) / perSample;
	for (int i = 0; i <= samples + 5; i++) {
		float angle;
		const float position = from + (to - from) * std::min(1.0f, static_cast<float>(i) / samples);
		CHECK(angleAt(position, angle, noise));
		stepper.add(tracker.update(angle));
		steps += stepper.getSteps();
		stepper.clearSteps();
	}
	return steps;
}

static void testVolume() {
	for (int start = 0; start < 360; start += 7) {
		CHECK(std::abs(turn(start, start + 727, 1.0f, 0.005f) - 48) <= 1); // two turns
		CHECK(std::abs(turn(start, start - 727, 1.0f, 0.005f) + 48) <= 1);
		CHECK(std::abs(turn(start, start + 727, 60.0f, 0.005f) - 48) <= 1); // fast
	}

	// Untouched knob with noise, and wiper losing contact for single samples
	for (int start = 0; start < 360; start += 5) {
		EndlessPotTracker tracker;
		EndlessPotStepper stepper(15.0f);
		for (int i = 0; i < 5000; i++) {
			float angle;
			CHECK(angleAt(start + ((i % 100 == 50) ? 70.0f : 0.0f), angle, 0.01f));
			stepper.add(tracker.update(angle));
			CHECK(stepper.getSteps() == 0);
		}
	}

	// No jump after the potentiometer was gone
	EndlessPotTracker tracker;
	tracker.update(10.0f);
	tracker.reset();
	CHECK(tracker.update(170.0f) == 0.0f);
}

struct Jog {
	EndlessPotJog jog {
		EndlessPotJog::Config {8.0f, 32.0f, 2.0f, 60.0f, 2.5f}
	  };
	EndlessPotTracker tracker;
	float rest; // electrical angle of the neutral position
	uint32_t now = 1000;
	float position = 0.0f;
	int seconds = 0;

	explicit Jog(const float _rest = 90.0f)
		: rest(_rest) { }

	void run(const uint32_t ms, const float target) {
		const uint32_t end = now + ms;
		while (now < end) {
			now += 28; // four wipers, one per run of the main loop
			position += std::clamp(target - position, -5.0f, 5.0f);
			float angle;
			CHECK(angleAt(rest + position, angle, 0.003f));
			jog.update(tracker.update(angle), now);
			seconds += jog.takeSeconds();
		}
	}
};

static void testJog() {
	Jog full;
	full.run(500, 0.0f);
	CHECK(!full.jog.isActive() && full.seconds == 0);
	full.run(2000, 35.0f);
	CHECK(full.jog.getSpeed() == 60.0f && full.seconds > 105 && full.seconds < 120);
	full.run(500, 2.0f); // spring doesn't return exactly
	CHECK(!full.jog.isActive());
	const int before = full.seconds;
	full.run(60000, 2.0f);
	CHECK(full.seconds == before);
	full.run(2000, -35.0f); // same speed backwards, although playback continues in between
	CHECK(full.jog.getSpeed() == -60.0f && before - full.seconds > 108 && before - full.seconds < 124);

	// Speed rises slowly at first: halfway there's far less than half of the speed
	float previous = 0.0f;
	for (int deflection = 10; deflection <= 35; deflection += 5) {
		Jog curve;
		curve.run(500, 0.0f);
		curve.run(1000, deflection);
		CHECK(curve.jog.getSpeed() >= previous);
		previous = curve.jog.getSpeed();
		if (deflection == 10) {
			CHECK(previous < 2.5f);
		} else if (deflection == 20) {
			CHECK(previous > 9.0f && previous < 15.0f);
		}
	}

	// Works for every neutral position
	for (int rest = 0; rest < 360; rest += 5) {
		for (int direction = -1; direction <= 1; direction += 2) {
			Jog jog(rest);
			jog.run(500, 0.0f);
			CHECK(!jog.jog.isActive());
			jog.run(1000, 35.0f * direction);
			CHECK(jog.jog.getSpeed() * direction > 55.0f);
			jog.run(500, 0.0f);
			CHECK(!jog.jog.isActive());
		}
	}

	Jog held; // held while switching on: neutral position is wrong at first
	held.run(500, 0.0f);
	held.run(119000, 40.0f);
	CHECK(held.jog.isActive());
	held.run(3000, 40.0f);
	CHECK(!held.jog.isActive());
}

int main() {
	testAngle();
	testVolume();
	testJog();
	printf(failures ? "%d checks failed\n" : "All checks passed\n", failures);
	return failures ? 1 : 0;
}
