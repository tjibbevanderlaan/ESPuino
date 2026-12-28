#pragma once

// Hardware-independent part of the endless potentiometer support; tested by test/endlesspot.

#include <algorithm>
#include <cmath>
#include <stdint.h>

// Angle (0...360) of a potentiometer whose wipers deliver triangle waves that are 90 degrees apart.
// a and b are the wiper voltages relative to the supply voltage (0...1).
// For triangles |x| + |y| is constant, which makes this exact where atan2() would be up to 4 degrees off.
// Returns false if the voltages can't come from such a potentiometer (e.g. because it isn't connected).
inline bool EndlessPot_GetAngle(const float a, const float b, float &angle) {
	const float x = 2.0f * a - 1.0f;
	const float y = 2.0f * b - 1.0f;
	const float sum = std::fabs(x) + std::fabs(y);
	if (!(sum > 0.7f && sum < 1.25f)) {
		return false;
	}
	const float part = 90.0f * y / sum;
	angle = (x >= 0.0f) ? part : 180.0f - part;
	if (angle < 0.0f) {
		angle += 360.0f;
	}
	return true;
}

// Turns absolute angles into relative rotation. A median of three swallows single outliers, as caused by
// a wiper that loses contact for a moment.
class EndlessPotTracker {
public:
	// Returns the rotation in degrees since the last call
	float update(const float angle) {
		if (!primed) {
			primed = true;
			lastAngle = angle;
			history[0] = history[1] = history[2] = 0.0f;
			return 0.0f;
		}
		float delta = angle - lastAngle;
		if (delta > 180.0f) {
			delta -= 360.0f;
		} else if (delta < -180.0f) {
			delta += 360.0f;
		}
		lastAngle = angle;

		// Positions relative to the last median that was handed out
		const float newest = history[2] + delta;
		history[0] = history[1];
		history[1] = history[2];
		history[2] = newest;
		const float median = std::max(std::min(history[0], history[1]), std::min(std::max(history[0], history[1]), history[2]));
		for (float &position : history) {
			position -= median;
		}
		return median;
	}

	// Next angle is a new starting point
	void reset() {
		primed = false;
	}

private:
	bool primed = false;
	float lastAngle = 0.0f;
	float history[3] = {};
};

// Collects rotation until it is worth at least one step
class EndlessPotStepper {
public:
	explicit EndlessPotStepper(const float _degreesPerStep)
		: degreesPerStep(_degreesPerStep) { }

	void add(const float degrees) {
		rotation += degrees;
	}

	int32_t getSteps() const {
		return static_cast<int32_t>(rotation / degreesPerStep);
	}

	// Drops all full steps but keeps the remainder, so that nothing gets lost while turning fast
	void clearSteps() {
		rotation -= getSteps() * degreesPerStep;
	}

private:
	const float degreesPerStep;
	float rotation = 0.0f;
};

// Spring-loaded knob: the further it is deflected from its neutral position, the faster it winds
class EndlessPotJog {
public:
	struct Config {
		float deadzone; // degrees
		float fullDeflection; // degrees
		float minSpeed; // multiple of the normal playback speed
		float maxSpeed;
		float curve; // exponent
	};

	explicit EndlessPotJog(const Config &_config)
		: config(_config) { }

	// The position at the first call is taken as neutral
	void update(const float rotation, const uint32_t now) {
		const float seconds = initialized ? std::min((now - lastUpdate) / 1000.0f, 0.1f) : 0.0f;
		initialized = true;
		lastUpdate = now;
		deflection += rotation;

		if (std::fabs(deflection - restingDeflection) > restingTolerance) {
			restingDeflection = deflection;
			restingSince = now;
		}

		if (!active) {
			if (std::fabs(deflection) < config.deadzone) {
				// The spring doesn't return to exactly the same position each time: follow it slowly
				deflection -= deflection * std::min(seconds / neutralFollowSeconds, 1.0f);
				return;
			}
			active = true;
		} else if (std::fabs(deflection) < config.deadzone * 0.6f) {
			active = false;
			pendingSeconds = 0.0f;
			return;
		} else if (now - restingSince > restingTimeoutMs) {
			// Nobody holds it that long: it was already deflected when the neutral position was determined
			reset();
			return;
		}
		// Playback itself already advances by one second per second
		pendingSeconds += (getSpeed() - 1.0f) * seconds;
	}

	// Multiple of the normal playback speed, negative for winding backwards
	float getSpeed() const {
		if (!active) {
			return 1.0f;
		}
		const float range = std::max(config.fullDeflection - config.deadzone, 1.0f);
		const float amount = std::clamp((std::fabs(deflection) - config.deadzone) / range, 0.0f, 1.0f);
		const float speed = config.minSpeed + (config.maxSpeed - config.minSpeed) * std::pow(amount, config.curve);
		return (deflection > 0.0f) ? speed : -speed;
	}

	// Full seconds to jump; the remainder is kept
	int32_t takeSeconds() {
		const int32_t seconds = static_cast<int32_t>(pendingSeconds);
		pendingSeconds -= seconds;
		return seconds;
	}

	bool isActive() const {
		return active;
	}

	// Takes the current position as neutral
	void reset() {
		active = false;
		pendingSeconds = 0.0f;
		deflection = 0.0f;
		restingDeflection = 0.0f;
	}

private:
	static constexpr float neutralFollowSeconds = 5.0f;
	static constexpr float restingTolerance = 2.0f;
	static constexpr uint32_t restingTimeoutMs = 120000;

	const Config config;
	bool initialized = false;
	bool active = false;
	uint32_t lastUpdate = 0;
	uint32_t restingSince = 0;
	float deflection = 0.0f;
	float restingDeflection = 0.0f;
	float pendingSeconds = 0.0f;
};
