// Checks harmony.h: the scale tables, chords as notes, snapping, and filling in global settings.
// test_chord_quantise.cpp checks every key and chord.

#include <vector>

#include <unity.h>

#include "Arduino.h"
#include "scales.h"

static std::vector<int> as_vector(const chord_notes_t &notes) {
	return std::vector<int>(notes.begin(), notes.end());
}

// The step tables in harmony.h say the same as the interval text shown in menus.
void test_harmony_scale_tables() {
	TEST_ASSERT_EQUAL_INT(NUMBER_SCALE_INDEXES, NUMBER_SCALES);
	for (int i = 0; i < NUMBER_SCALE_PATTERNS; ++i) {
		const scale_pattern_t *parsed = make_scale_pattern_t_from_string(scale_patterns[i]->interval_pattern, "");
		TEST_ASSERT_EQUAL_INT8_ARRAY(parsed->steps, scale_patterns[i]->steps, PITCHES_PER_SCALE);
		TEST_ASSERT_EQUAL_INT8_ARRAY(parsed->steps, scale_pattern_steps[i], PITCHES_PER_SCALE);
		delete parsed;
	}
}

void test_harmony_chord_notes() {
	harmony_t harmony = { { SCALE_MAJOR, SCALE_ROOT_C }, { CHORD::TRIAD, 1, 0 } };
	TEST_ASSERT_TRUE(as_vector(harmony.chord_notes(5)) == (std::vector<int> { 60, 64, 67 }));
	harmony.chord.inversion = 1;
	TEST_ASSERT_TRUE(as_vector(harmony.chord_notes(5)) == (std::vector<int> { 64, 67, 72 }));
	TEST_ASSERT_TRUE(as_vector(harmony.chord_on(62, CHORD::SEVENTH)) == (std::vector<int> { 62, 65, 69, 72 }));

	// Oct+1 inverted once is the same pitch twice: it comes back once
	TEST_ASSERT_TRUE(as_vector(harmony.chord_on(60, CHORD::OCTAVE_1, 1)) == (std::vector<int> { 72 }));
	// the top of the MIDI range cuts a chord short
	TEST_ASSERT_TRUE(as_vector(harmony.chord_on(124, CHORD::TRIAD)) == (std::vector<int> { 124, 127 }));

	TEST_ASSERT_TRUE(harmony.chord_on(61, CHORD::TRIAD).empty());       // not in the scale
	TEST_ASSERT_TRUE(harmony.chord_on(60, CHORD::NONE).empty());
	harmony.chord.degree = -1;
	TEST_ASSERT_FALSE(harmony.has_chord());
	TEST_ASSERT_TRUE(harmony.chord_notes(5).empty());
	TEST_ASSERT_TRUE(harmony.chord_tones().empty());
	TEST_ASSERT_EQUAL_INT(NOTE_OFF, harmony.chord_notes(5).bass());
	TEST_ASSERT_EQUAL_INT(NOTE_OFF, harmony.chord_notes(5).topline());
}

void test_harmony_snap() {
	const harmony_t harmony = { { SCALE_MAJOR, SCALE_ROOT_C }, { CHORD::TRIAD, 1, 0 } };
	const pitch_set_t scale = harmony.scale_tones();
	TEST_ASSERT_EQUAL_INT(62, snap_pitch(61, scale));
	TEST_ASSERT_EQUAL_INT(60, snap_pitch(61, scale, snap_t::DOWN));
	TEST_ASSERT_EQUAL_INT(NOTE_OFF, snap_pitch(NOTE_OFF, scale));

	// D is equally far from C and E: always up, whatever the inversion
	for (int8_t inversion = 0; inversion < 4; ++inversion) {
		harmony_t inverted = harmony;
		inverted.chord.inversion = inversion;
		TEST_ASSERT_EQUAL_INT(64, snap_pitch(62, inverted.chord_tones(), snap_t::NEAREST));
	}
	TEST_ASSERT_EQUAL_INT(7, harmony.scale_note_count());
	for (int degree = 1; degree <= 7; ++degree)
		TEST_ASSERT_EQUAL_INT(harmony.degree_pitch(degree, 4), harmony.scale_note(degree, 4));
	TEST_ASSERT_EQUAL_INT(NOTE_OFF, snap_pitch(62, harmony.chord_tones(), snap_t::NEAREST, 1));
	TEST_ASSERT_EQUAL_INT(NOTE_OFF, snap_pitch(62, pitch_set_t()));

	// at the ends of the range it goes the only way it can
	pitch_set_t only_c;
	only_c.add(SCALE_ROOT_C);
	TEST_ASSERT_EQUAL_INT(120, snap_pitch(127, only_c));
	pitch_set_t only_b;
	only_b.add(SCALE_ROOT_B);
	TEST_ASSERT_EQUAL_INT(11, snap_pitch(0, only_b, snap_t::DOWN));
}

void test_harmony_setting() {
	const harmony_t global = { { 5, SCALE_ROOT_A }, { CHORD::SUS4, 4, 2 } };

	const harmony_t inherited = harmony_setting_t().resolve(global);
	TEST_ASSERT_EQUAL_INT(5, inherited.scale.scale_number);
	TEST_ASSERT_EQUAL_INT(SCALE_ROOT_A, inherited.scale.root_note);
	TEST_ASSERT_FALSE(inherited.chord.diff(global.chord));

	harmony_setting_t own_root;
	own_root.scale.root_note = SCALE_ROOT_D;
	TEST_ASSERT_EQUAL_INT(SCALE_ROOT_D, own_root.resolve(global).scale.root_note);
	TEST_ASSERT_EQUAL_INT(5, own_root.resolve(global).scale.scale_number);

	// nothing global set up: no key, so every note is allowed
	const harmony_t unset = harmony_setting_t().resolve(get_global_harmony());
	TEST_ASSERT_FALSE(unset.has_key());
	TEST_ASSERT_FALSE(unset.has_chord());
	TEST_ASSERT_EQUAL_INT(61, snap_pitch(61, unset.scale_tones()));
}

void test_harmony_quantiser() {
	harmony_t harmony = { { SCALE_MAJOR, SCALE_ROOT_C }, { CHORD::OCTAVE_1, 1, 0 } };   // C only
	quantiser_t quantiser;
	TEST_ASSERT_EQUAL_INT(61, quantiser.apply(61, harmony));
	quantiser.mode = QUANTISE_MODE_SCALE;
	TEST_ASSERT_EQUAL_INT(62, quantiser.apply(61, harmony));
	quantiser.mode = QUANTISE_MODE_CHORD;
	TEST_ASSERT_EQUAL_INT(60, quantiser.apply(61, harmony));
	TEST_ASSERT_EQUAL_INT(NOTE_OFF, quantiser.apply(66, harmony));      // too far
	quantiser.drop_out_of_range = false;
	TEST_ASSERT_EQUAL_INT(66, quantiser.apply(66, harmony));

	harmony.chord.degree = 0;       // no chord: uses the scale
	TEST_ASSERT_EQUAL_INT(62, quantiser.apply(61, harmony));
	TEST_ASSERT_EQUAL_INT(QUANTISE_MODE_SCALE, quantiser.get_effective_mode(harmony));
}

// Scales without seven notes: notes go to the scale, and chords come from a seven-note one.
void test_harmony_pentatonic() {
	harmony_t harmony = { { 37, SCALE_ROOT_A }, { CHORD::TRIAD, 4, 0 } };     // A minor pentatonic: A C D E G
	TEST_ASSERT_EQUAL_STRING("Minor pentatonic", scales[37]->label);
	TEST_ASSERT_EQUAL_INT(67, snap_pitch(65, harmony.scale_tones()));       // F goes to G
	TEST_ASSERT_EQUAL_INT(65, snap_pitch(65, harmony.chord_scale_tones())); // but chords can use it
	TEST_ASSERT_EQUAL_INT(5, harmony.scale_note_count());
	TEST_ASSERT_EQUAL_INT(7, harmony.scale_note(5) - 12);       // the fifth note is G
	TEST_ASSERT_EQUAL_INT(NOTE_OFF, harmony.scale_note(6));
	// the chords of A minor: degree 4 is D minor
	TEST_ASSERT_TRUE(as_vector(harmony.chord_notes(4)) == (std::vector<int> { 62, 65, 69 }));
	char roman[DEGREE_ROMAN_LENGTH];
	TEST_ASSERT_EQUAL_STRING("iv ", harmony.scale.get_degree_roman(harmony.chord, roman, sizeof(roman)));
}

// Borrowed chords come from another scale on the same root, and leave the key alone.
void test_harmony_borrowed() {
	harmony_t harmony = { { SCALE_MAJOR, SCALE_ROOT_C }, { CHORD::TRIAD, 4, 0, 5 } };    // iv of C minor
	char text[CHORD_NAME_LENGTH];
	TEST_ASSERT_TRUE(as_vector(harmony.chord_notes(5)) == (std::vector<int> { 65, 68, 72 }));
	TEST_ASSERT_EQUAL_STRING("iv ", harmony.scale.get_degree_roman(harmony.chord, text, sizeof(text)));

	harmony.chord.degree = 6;       // A flat major
	TEST_ASSERT_TRUE(as_vector(harmony.chord_notes(5)) == (std::vector<int> { 68, 72, 75 }));
	TEST_ASSERT_EQUAL_STRING("bVI ", harmony.scale.get_degree_roman(harmony.chord, text, sizeof(text)));
	TEST_ASSERT_EQUAL_STRING("G# Triad", get_chord_name(harmony.scale, harmony.chord, text, sizeof(text)));

	TEST_ASSERT_TRUE(harmony.scale_tones().contains(69));       // the key still has A
	TEST_ASSERT_FALSE(harmony.scale_tones().contains(68));
	quantiser_t quantiser;
	quantiser.mode = QUANTISE_MODE_CHORD;
	TEST_ASSERT_EQUAL_INT(68, quantiser.apply(69, harmony));    // but the chord has A flat

	chord_identity_t own = harmony.chord;
	own.borrowed_scale = SCALE_GLOBAL;
	TEST_ASSERT_TRUE(own.diff(harmony.chord));
	TEST_ASSERT_EQUAL_INT(5, harmony_setting_t().resolve(harmony).chord.borrowed_scale);
}
