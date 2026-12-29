#pragma once

#include <cstdint>

// Hardware-independent part of the card switch, see test/cardswitch/test_logic.cpp

// Debounces the switch: a new state counts once the switch has been in it for debounceMs without interruption.
class CardSwitchDebouncer {
public:
	explicit CardSwitchDebouncer(const uint32_t debounceMs)
		: debounceMs(debounceMs) { }

	// Returns true if the debounced state has changed
	bool update(const bool closed, const uint32_t now) {
		if (closed == inserted) {
			pending = false;
			return false;
		}
		if (!pending) {
			pending = true;
			pendingSince = now;
			return false;
		}
		if (now - pendingSince < debounceMs) {
			return false;
		}
		pending = false;
		inserted = closed;
		return true;
	}

	bool isInserted() const {
		return inserted;
	}

private:
	const uint32_t debounceMs;
	bool inserted = false;
	bool pending = false;
	uint32_t pendingSince = 0;
};

// Tells the reader when to read: from the moment a card is inserted until it has been read once.
class CardSwitchReadGate {
public:
	enum class Action : uint8_t {
		Start, // another card was inserted (or the card was inserted again): forget the last one and start reading
		Read, // keep trying, the card hasn't been read yet
		Stop, // nothing to read anymore: switch the reader's RF-field off
		Idle // nothing to do
	};

	// insertion: number of the current insertion, 0 = no card inserted
	Action update(const uint32_t insertion) {
		if (insertion != lastInsertion) {
			lastInsertion = insertion;
			if (insertion != 0) {
				reading = true;
				return Action::Start;
			}
		}
		if (insertion != 0 && !cardRead()) {
			return Action::Read;
		}
		if (reading) {
			reading = false;
			return Action::Stop;
		}
		return Action::Idle;
	}

	// Call it with the current insertion once a card was read. Returns false if the card isn't the one that is
	// inserted now, i.e. if it was ejected while it was being read.
	bool setCardRead(const uint32_t insertion) {
		if (insertion == 0 || insertion != lastInsertion) {
			return false;
		}
		readInsertion = insertion;
		return true;
	}

private:
	bool cardRead() const {
		return readInsertion == lastInsertion;
	}

	uint32_t lastInsertion = 0;
	uint32_t readInsertion = 0;
	bool reading = true; // the reader's state after boot is unknown: start with Stop if there's no card
};
