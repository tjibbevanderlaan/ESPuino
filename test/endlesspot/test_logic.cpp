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

static bool angleAt(const float degrees, float &angle, const float noise = 0.0f, const float max = 1.0f) {
	auto wiper = [&](const float d) {
		return std::min(taper(d) + noise * (rand() / (RAND_MAX / 2.0f) - 1.0f), max);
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
static int turn(const float from, const float to, const float perSample, const float noise, const float max = 1.0f) {
	EndlessPotTracker tracker;
	EndlessPotStepper stepper(15.0f);
	int steps = 0;
	const int samples = std::abs(to - from) / perSample;
	for (int i = 0; i <= samples + 5; i++) {
		float angle;
		const float position = from + (to - from) * std::min(1.0f, static_cast<float>(i) / samples);
		CHECK(angleAt(position, angle, noise, max));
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
		CHECK(std::abs(turn(start, start + 727, 1.0f, 0.01f, 0.94f) - 48) <= 1); // ESP32's ADC ends at about 3.1 V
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
		EndlessPotJog::Config {8.0f, 45.0f, 2.0f, 12.0f}
	};
	uint32_t now = 1000;
	float position = 0.0f;
	int steps = 0, started = 0, released = 0, aborted = 0;

	void run(const uint32_t ms, const float target) {
		const uint32_t end = now + ms;
		while (now < end) {
			now += 28;
			const float move = std::clamp(target - position, -10.0f, 10.0f);
			position += move;
			const auto event = jog.update(move, now);
			started += event == EndlessPotJog::Event::Started;
			released += event == EndlessPotJog::Event::Released;
			aborted += event == EndlessPotJog::Event::Aborted;
			steps += jog.takeSteps();
		}
	}
};

static void testJog() {
	Jog full;
	full.run(500, 0.0f);
	CHECK(full.started == 0 && full.steps == 0);
	full.run(2000, 45.0f);
	CHECK(full.started == 1 && full.steps >= 21 && full.steps <= 25);
	full.run(500, 2.0f); // spring doesn't return exactly
	CHECK(full.released == 1 && !full.jog.isActive());
	const int before = full.steps;
	full.run(60000, 2.0f);
	CHECK(full.steps == before && full.started == 1);
	full.run(1000, -45.0f);
	CHECK(full.started == 2 && full.steps < before - 8);

	Jog slight;
	slight.run(2000, 10.0f);
	CHECK(slight.steps >= 4 && slight.steps <= 7);

	Jog flick; // responds immediately, even to a short flick
	flick.run(60, -15.0f);
	flick.run(200, 0.0f);
	CHECK(flick.steps == -1 && flick.released == 1);

	Jog held; // held while switching on: neutral position is wrong at first
	held.run(500, 0.0f);
	held.run(29000, 40.0f);
	CHECK(held.aborted == 0);
	held.run(3000, 40.0f);
	CHECK(held.aborted == 1 && !held.jog.isActive());
}

int main() {
	testAngle();
	testVolume();
	testJog();
	printf(failures ? "%d checks failed\n" : "All checks passed\n", failures);
	return failures ? 1 : 0;
}
