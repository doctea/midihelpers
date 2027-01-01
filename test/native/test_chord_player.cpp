// Plays chords through the real ChordPlayer and checks what reaches its callbacks.

#include <cstdio>
#include <string>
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

// Inverted octave chords put two tones on the same pitch (Oct+1 inverted once is the same note twice).
// The player plays such a pitch once, so it must stop it once too.
void test_chord_player_octave_inversions() {
	const CHORD::Type types[] = { CHORD::OCTAVE_1, CHORD::OCTAVE_2, CHORD::OCTAVE_3 };
	for (CHORD::Type type : types) {
		for (int inversion = 0; inversion <= MAX_INVERSIONS; ++inversion) {
			PlayedChord played = play_and_stop(60, type, inversion);
			std::printf("%s, inversion %d: %d notes on, %d notes off\n",
				chords[type].label, inversion, (int)played.notes_on.size(), (int)played.notes_off.size());
			TEST_ASSERT_TRUE(played.notes_on == played.notes_off);
		}
	}
}

// With retriggering off, a chord change leaves notes that are in both chords playing, and sends all
// the note offs before the note ons.
void test_chord_player_keeps_held_notes() {
	std::vector<std::string> events;
	auto log = [&](const char *kind) {
		return [&events, kind](int8_t, int8_t note, int8_t) { events.push_back(std::string(kind) + std::to_string(note)); };
	};
	ChordPlayer player(log("on "), log("off "), log("bass on "), log("bass off "), log("top on "), log("top off "));
	player.set_scale_root(SCALE_ROOT_C);
	player.set_scale(SCALE_MAJOR);
	player.set_retrigger_held_notes(false);

	player.play_chord(60, CHORD::TRIAD, 0);    // C E G
	events.clear();
	player.play_chord(57, CHORD::TRIAD, 0);    // A C E: G goes, A comes, C and E stay
	const std::vector<std::string> change = {
		"off 67", "bass off 60", "top off 67", "on 57", "bass on 57", "top on 64"
	};
	TEST_ASSERT_TRUE(events == change);

	events.clear();
	player.play_chord(57, CHORD::TRIAD, 0);    // the same chord again: nothing to send
	TEST_ASSERT_EQUAL_INT(0, events.size());

	events.clear();
	player.play_chord(60, CHORD::TRIAD, 1);    // E G C: the C moves up an octave, E stays
	const std::vector<std::string> inverted = {
		"off 57", "off 60", "bass off 57", "top off 64", "on 67", "on 72", "bass on 64", "top on 72"
	};
	TEST_ASSERT_TRUE(events == inverted);

	events.clear();
	player.stop_chord();
	const std::vector<std::string> stopped = { "off 64", "off 67", "off 72", "bass off 64", "top off 72" };
	TEST_ASSERT_TRUE(events == stopped);

	// with retriggering on (the default), every note is stopped and played again
	player.set_retrigger_held_notes(true);
	player.play_chord(60, CHORD::TRIAD, 0);
	events.clear();
	player.play_chord(60, CHORD::TRIAD, 0);
	TEST_ASSERT_EQUAL_INT(10, events.size());
}

// GLOBAL (-1) and NONE (8) used to index outside chords[].
void test_chord_type_bounds() {
	chord_identity_t none_identity = {CHORD::NONE, 1, 0};
	TEST_ASSERT_EQUAL_STRING("---", none_identity.get_name());

	chord_instance_t instance;
	instance.clear();
	TEST_ASSERT_EQUAL_STRING("---", instance.get_label());

	// NONE has no notes
	const harmony_t c_major = { { SCALE_MAJOR, SCALE_ROOT_C }, { CHORD::TRIAD, 1, 0 } };
	TEST_ASSERT_TRUE(c_major.chord_on(60, CHORD::NONE).empty());
	// GLOBAL falls back to the global chord type, or TRIAD when there is none
	CHORD::Type type = CHORD::GLOBAL;
	int8_t inversion = CHORD_GLOBAL_INVERSION;
	ChordPlayer::resolve_global_chord(type, inversion);
	TEST_ASSERT_EQUAL_INT(CHORD::TRIAD, type);
	TEST_ASSERT_EQUAL_INT(0, inversion);
}

// A player with its own key builds the whole chord in that key, root included.
void test_chord_player_own_key() {
	scale_identity_t global_scale;      // C major
	set_global_scale_identity_target(&global_scale);

	std::vector<int> notes;
	auto ignore = [](int8_t, int8_t, int8_t) {};
	ChordPlayer player([&](int8_t, int8_t note, int8_t) { notes.push_back(note); }, ignore);
	player.set_scale_root(SCALE_ROOT_C_SHARP);
	player.set_scale(SCALE_MAJOR);
	player.play_chord(chord_identity_t { CHORD::TRIAD, 1, 0 });
	set_global_scale_identity_target(nullptr);

	const std::vector<int> expected = { 1, 5, 8 };     // C# F G#
	TEST_ASSERT_TRUE(notes == expected);
}

void test_chord_player_plays_notes() {
	std::vector<int> notes_on, notes_off;
	int bass = NOTE_OFF, topline = NOTE_OFF;
	auto ignore = [](int8_t, int8_t, int8_t) {};
	ChordPlayer player(
		[&](int8_t, int8_t note, int8_t) { notes_on.push_back(note); },
		[&](int8_t, int8_t note, int8_t) { notes_off.push_back(note); },
		[&](int8_t, int8_t note, int8_t) { bass = note; },
		ignore,
		[&](int8_t, int8_t note, int8_t) { topline = note; },
		ignore
	);
	const harmony_t harmony = { { SCALE_MAJOR, SCALE_ROOT_C }, { CHORD::SEVENTH, 5, 1 } };
	player.play(harmony.chord_notes(4));

	const std::vector<int> expected = { 59, 62, 65, 67 };      // G7/B
	TEST_ASSERT_TRUE(notes_on == expected);
	TEST_ASSERT_EQUAL_INT(59, bass);
	TEST_ASSERT_EQUAL_INT(67, topline);
	player.stop();
	TEST_ASSERT_TRUE(notes_off == expected);
}

// A borrowed chord is played from its own scale, and a chord generator playing its root finds it too.
void test_chord_player_borrowed() {
	scale_identity_t global_scale;      // C major
	chord_identity_t global_chord = { CHORD::TRIAD, 6, 0, 5 };      // A flat major, from C minor
	set_global_scale_identity_target(&global_scale);
	set_global_chord_identity_target(&global_chord);

	std::vector<int> notes;
	auto ignore = [](int8_t, int8_t, int8_t) {};
	ChordPlayer player([&](int8_t, int8_t note, int8_t) { notes.push_back(note); }, ignore);
	player.play_chord(global_chord);
	TEST_ASSERT_TRUE(notes == (std::vector<int> { 8, 12, 15 }));

	// a chord that isn't borrowed, while the global one is
	notes.clear();
	player.play_chord(chord_identity_t { CHORD::TRIAD, 6, 0 });
	TEST_ASSERT_TRUE(notes == (std::vector<int> { 9, 12, 16 }));
	player.stop_chord();

	notes.clear();
	player.set_play_mode(ChordPlayer::play_mode_t::CHORDS);
	player.set_selected_chord(CHORD::GLOBAL);
	player.trigger_on_for_pitch(8, 100, CHORD::GLOBAL, CHORD_GLOBAL_INVERSION);
	TEST_ASSERT_TRUE(notes == (std::vector<int> { 8, 12, 15 }));

	set_global_scale_identity_target(nullptr);
	set_global_chord_identity_target(nullptr);
}

// One choice of what to play, saved as the two settings that it used to be.
void test_chord_player_play_mode() {
	using play_mode_t = ChordPlayer::play_mode_t;
	scale_identity_t global_scale;      // C major
	set_global_scale_identity_target(&global_scale);

	std::vector<int> notes;
	auto ignore = [](int8_t, int8_t, int8_t) {};
	ChordPlayer player([&](int8_t, int8_t note, int8_t) { notes.push_back(note); }, ignore);
	player.setup_saveable_settings();
	auto played = [&](play_mode_t mode) {
		notes.clear();
		player.set_play_mode(mode);
		player.trigger_on_for_pitch(61);
		return notes;
	};
	TEST_ASSERT_TRUE(played(play_mode_t::NOTES) == (std::vector<int> { 61 }));
	TEST_ASSERT_TRUE(played(play_mode_t::SCALE_NOTES) == (std::vector<int> { 62 }));
	TEST_ASSERT_TRUE(played(play_mode_t::CHORDS) == (std::vector<int> { 62, 65, 69 }));

	// every old pair of settings, loaded over every mode
	const play_mode_t modes[] = { play_mode_t::NOTES, play_mode_t::SCALE_NOTES, play_mode_t::CHORDS };
	for (play_mode_t before : modes) {
		for (int pair = 0 ; pair < 4 ; pair++) {
			const bool quantise = pair & 1, play_chords = pair & 2;
			play_mode_t expected = play_mode_t::NOTES;
			if (quantise && play_chords)
				expected = play_mode_t::CHORDS;
			else if (quantise)
				expected = play_mode_t::SCALE_NOTES;

			player.set_play_mode(before);
			TEST_ASSERT_TRUE(player.settings[0].setting->parse_key_value("quantise", quantise ? "1" : "0"));
			TEST_ASSERT_TRUE(player.settings[1].setting->parse_key_value("play_chords", play_chords ? "1" : "0"));
			TEST_ASSERT_TRUE(player.get_play_mode() == expected);
			const std::string first = player.settings[0].setting->get_line();
			const std::string second = player.settings[1].setting->get_line();
			TEST_ASSERT_EQUAL(expected != play_mode_t::NOTES, first.substr(first.find('=') + 1) != "0" && first.substr(first.find('=') + 1) != "false");
			TEST_ASSERT_EQUAL(expected == play_mode_t::CHORDS, second.substr(second.find('=') + 1) != "0" && second.substr(second.find('=') + 1) != "false");
		}
	}
	set_global_scale_identity_target(nullptr);
}
