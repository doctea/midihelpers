// Plays chords through the real ChordPlayer and checks what reaches its callbacks.

#include <cstdio>
#include <vector>

#include <unity.h>

#include "Arduino.h"

// ChordPlayer times itself for its debug output; the Arduino stub has no clock.
static uint32_t millis() { return 0; }

#include "chord_player.h"

namespace {
	struct PlayedChord {
		std::vector<int> notes_on;
		std::vector<int> notes_off;
		int bass = NOTE_OFF;
		int topline = NOTE_OFF;
	};

	PlayedChord play_and_stop(int8_t root, CHORD::Type type, int8_t inversion) {
		PlayedChord played;
		ChordPlayer player(
			[&](int8_t, int8_t note, int8_t) { played.notes_on.push_back(note); },
			[&](int8_t, int8_t note, int8_t) { played.notes_off.push_back(note); },
			[&](int8_t, int8_t note, int8_t) { played.bass = note; },
			[](int8_t, int8_t, int8_t) {},
			[&](int8_t, int8_t note, int8_t) { played.topline = note; },
			[](int8_t, int8_t, int8_t) {}
		);
		player.set_scale_root(SCALE_ROOT_C);
		player.set_scale(SCALE_MAJOR);
		player.play_chord(root, type, inversion);
		player.stop_chord();
		return played;
	}
}

void test_chord_player_inversions() {
	const int inversion_count = 4;
	const int expected[inversion_count][3] = {
		{ 60, 64, 67 },
		{ 64, 67, 72 },
		{ 67, 72, 76 },
		{ 72, 76, 79 }
	};

	// Print every inversion before asserting, so a failure still shows them all.
	PlayedChord played[inversion_count];
	for (int inversion = 0; inversion < inversion_count; ++inversion) {
		played[inversion] = play_and_stop(60, CHORD::TRIAD, inversion);
		std::printf("C triad, inversion %d: notes", inversion);
		for (int note : played[inversion].notes_on)
			std::printf(" %d", note);
		std::printf(", lowest (bass callback) %d\n", played[inversion].bass);
	}

	for (int inversion = 0; inversion < inversion_count; ++inversion) {
		TEST_ASSERT_EQUAL_INT(3, played[inversion].notes_on.size());
		for (int tone = 0; tone < 3; ++tone)
			TEST_ASSERT_EQUAL_INT(expected[inversion][tone], played[inversion].notes_on[tone]);
		TEST_ASSERT_EQUAL_INT(expected[inversion][0], played[inversion].bass);
		TEST_ASSERT_EQUAL_INT(expected[inversion][2], played[inversion].topline);
		TEST_ASSERT_TRUE(played[inversion].notes_on == played[inversion].notes_off);
	}
}
