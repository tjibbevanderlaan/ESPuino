#include <Arduino.h>
#include "settings.h"

#include "CardSwitch.h"

#ifdef CARD_SWITCH_ENABLE
	#include "AudioPlayer.h"
	#include "CardSwitchLogic.h"
	#include "Log.h"
	#include "Port.h"
	#include "Queues.h"
	#include "System.h"

	#include <atomic>

static std::atomic<uint32_t> currentInsertion {0};

uint32_t CardSwitch_GetInsertion(void) {
	return currentInsertion.load();
}

static void CardSwitch_HandleEjection(void) {
	xQueueReset(gRfidCardQueue); // The card may just have been read: don't start it anymore

	if (!gPlayProperties.pausePlay && !gPlayProperties.playlistFinished && gPlayProperties.playMode != NO_PLAYLIST && System_GetOperationMode() != OPMODE_BLUETOOTH_SINK) {
		AudioPlayer_SetTrackControl(PAUSEPLAY);
	}
}

// Has to run in the loop() task and after Button_Cyclic(), which reads the port-expander.
// Intentionally independent of the controls lock: ejecting a card always has to stop playback.
void CardSwitch_Cyclic(void) {
	static CardSwitchDebouncer debouncer(cardSwitchDebounceMs);
	static uint32_t insertions = 0;

	// The switch replaces "pause if RFID-tag is removed": same behaviour (inserting the same card again
	// resumes playback), whatever is configured in the web interface.
	gPlayProperties.pauseIfRfidRemoved = true;
	gPlayProperties.dontAcceptRfidTwice = false;

	if (!debouncer.update(Port_Read(CARD_SWITCH) == cardSwitchInsertedLevel, millis())) {
		return;
	}

	System_UpdateActivityTimer();
	if (debouncer.isInserted()) {
		Log_Println("Card switch: card inserted", LOGLEVEL_NOTICE);
		currentInsertion.store(++insertions);
	} else {
		Log_Println("Card switch: card ejected", LOGLEVEL_NOTICE);
		currentInsertion.store(0);
		CardSwitch_HandleEjection();
	}
}
#else
void CardSwitch_Cyclic(void) {
}
#endif
