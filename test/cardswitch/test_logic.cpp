// Tests the hardware-independent part of the card switch on a PC:
//   g++ -std=c++17 -Wall -Wextra -Isrc test/cardswitch/test_logic.cpp -o /tmp/test_logic && /tmp/test_logic
#include "CardSwitchLogic.h"

#include <cstdio>

static int failures = 0;
#define CHECK(condition)                                          \
	do {                                                          \
		if (!(condition)) {                                       \
			printf("FAILED line %d: %s\n", __LINE__, #condition); \
			failures++;                                           \
		}                                                         \
	} while (0)

using Action = CardSwitchReadGate::Action;

static void testDebouncer() {
	CardSwitchDebouncer d(30);
	CHECK(!d.update(false, 0)); // no card at boot: no event
	CHECK(!d.isInserted());

	// contact bounce restarts the time
	CHECK(!d.update(true, 100));
	CHECK(!d.update(true, 120));
	CHECK(!d.update(false, 125));
	CHECK(!d.update(true, 130));
	CHECK(!d.update(true, 159));
	CHECK(d.update(true, 160));
	CHECK(d.isInserted());
	CHECK(!d.update(true, 200)); // only one event

	CHECK(!d.update(false, 300));
	CHECK(d.update(false, 330));
	CHECK(!d.isInserted());

	// overflow of millis()
	CHECK(!d.update(true, UINT32_MAX - 9));
	CHECK(!d.update(true, 10));
	CHECK(d.update(true, 20));
}

static void testReadGate() {
	CardSwitchReadGate gate;
	CHECK(gate.update(0) == Action::Stop); // RF-field off after boot
	CHECK(gate.update(0) == Action::Idle);

	// inserted: read until it succeeds, then stop
	CHECK(gate.update(1) == Action::Start);
	CHECK(gate.update(1) == Action::Read);
	CHECK(gate.setCardRead(1));
	CHECK(gate.update(1) == Action::Stop);
	CHECK(gate.update(1) == Action::Idle);
	CHECK(gate.update(0) == Action::Idle);

	// ejected before it was read
	CHECK(gate.update(2) == Action::Start);
	CHECK(!gate.setCardRead(0));
	CHECK(gate.update(0) == Action::Stop);
	CHECK(gate.update(0) == Action::Idle);

	// ejected and inserted again without the reader noticing the ejection
	CHECK(gate.update(3) == Action::Start);
	CHECK(gate.setCardRead(3));
	CHECK(gate.update(4) == Action::Start);
	CHECK(gate.update(4) == Action::Read);

	// the same, but during a read: that read doesn't count
	CHECK(!gate.setCardRead(5));
	CHECK(gate.update(5) == Action::Start);
	CHECK(gate.setCardRead(5));
	CHECK(gate.update(5) == Action::Stop);

	// card already inserted at boot
	CardSwitchReadGate boot;
	CHECK(boot.update(1) == Action::Start);
}

int main() {
	testDebouncer();
	testReadGate();
	printf(failures ? "%d check(s) failed\n" : "All tests passed\n", failures);
	return failures ? 1 : 0;
}
