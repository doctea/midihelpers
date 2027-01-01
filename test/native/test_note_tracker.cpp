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

// Two keys sent as the same note: it stops with the second one, not the first.
void test_note_tracker_shared_note() {
	NoteTracker tracker;
	tracker.press(61, 62);
	tracker.press(62, 62);
	TEST_ASSERT_EQUAL_INT(NOTE_OFF, tracker.release(61));
	TEST_ASSERT_TRUE(tracker.is_sounding(62));
	TEST_ASSERT_EQUAL_INT(62, tracker.release(62));
	TEST_ASSERT_FALSE(tracker.is_sounding(62));

	tracker.press(60, 64);
	tracker.clear_held();
	tracker.press(10, 10);
	TEST_ASSERT_FALSE(tracker.is_sounding(64));
}

void test_note_tracker_changed_note() {
	NoteTracker tracker;
	tracker.press(60, 60);
	TEST_ASSERT_EQUAL_INT(60, tracker.press(60, 62));       // moved: 60 has to stop
	TEST_ASSERT_FALSE(tracker.is_sounding(60));
	TEST_ASSERT_EQUAL_INT(NOTE_OFF, tracker.release(60));   // pressed twice
	TEST_ASSERT_EQUAL_INT(62, tracker.release(60));

	tracker.press(70, NOTE_OFF);                            // a key whose note was dropped
	TEST_ASSERT_TRUE(tracker.is_note_held(70));
	TEST_ASSERT_EQUAL_INT(NOTE_OFF, tracker.release(70));
	TEST_ASSERT_EQUAL_INT(0, tracker.count_held());
}
