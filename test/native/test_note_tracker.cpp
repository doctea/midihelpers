// Checks the NoteTracker's count of held notes.

#include <unity.h>

#include "Arduino.h"

static uint32_t micros() { return 0; }

#include "notetracker.h"

// A note off for a note that isn't held mustn't change the count of held notes: if the count reaches
// zero while notes are still held, their note offs are looked up as not held, and get dropped.
void test_note_tracker_extra_note_off() {
	NoteTracker tracker;
	tracker.held_note_on(60, 60);
	tracker.held_note_on(64, 64);
	tracker.held_note_off(64);
	tracker.held_note_off(64);     // a second note off for the same note

	TEST_ASSERT_EQUAL_INT(1, tracker.count_held());
	TEST_ASSERT_TRUE(tracker.is_note_held(60));
	TEST_ASSERT_EQUAL_INT(60, tracker.get_transposed_note_for(60));
}
