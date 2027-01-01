// The conductor's global chord: the base chord that gets set and saved, and the offsets on top of it.

#include <cstring>

#include <unity.h>

#include "Arduino.h"
using byte = uint8_t;	// for clock.h
#include "conductor.h"

// Conductor's clock controls aren't used here, but its settings refer to them.
volatile ClockMode clock_mode = CLOCK_INTERNAL;
volatile bool playing = false;
void change_clock_mode(ClockMode) {}
void clock_start() {}
void clock_stop() {}
void clock_continue() {}
void set_bpm(float) {}
float get_bpm() { return 120.0f; }

static void check_chord(const chord_identity_t &chord, int degree, int inversion) {
	TEST_ASSERT_EQUAL_INT(degree, chord.degree);
	TEST_ASSERT_EQUAL_INT(inversion, chord.inversion);
}

void test_conductor_chord_offsets() {
	Conductor conductor;
	int notifications = 0;
	conductor.register_harmony_change_callback(
		[&](const scale_identity_t &, const chord_identity_t &) { ++notifications; }
	);

	// no chord set: offsets do nothing
	conductor.set_chord_degree_offset(2);
	check_chord(conductor.get_chord_identity(), -1, 0);
	TEST_ASSERT_EQUAL_INT(0, notifications);

	// a new chord arrives with its offset already added, in one change
	conductor.set_chord_identity({ CHORD::TRIAD, 1, 1 });
	check_chord(conductor.get_chord_identity(), 3, 1);
	check_chord(get_global_harmony().chord, 3, 1);
	TEST_ASSERT_EQUAL_INT(1, conductor.get_chord_degree());
	TEST_ASSERT_EQUAL_INT(1, notifications);

	// a chord that matches the one in effect is still a new base chord
	conductor.set_chord_identity({ CHORD::TRIAD, 3, 1 });
	check_chord(conductor.get_chord_identity(), 5, 1);

	// degrees wrap both ways; inversions stop at the ends
	conductor.set_chord_degree(7);
	TEST_ASSERT_EQUAL_INT(2, conductor.get_chord_identity().degree);
	conductor.set_chord_degree(1);
	conductor.set_chord_degree_offset(-1);
	TEST_ASSERT_EQUAL_INT(7, conductor.get_chord_identity().degree);
	conductor.set_chord_inversion_offset(-4);
	TEST_ASSERT_EQUAL_INT(0, conductor.get_chord_identity().inversion);
	conductor.set_chord_inversion_offset(4);
	TEST_ASSERT_EQUAL_INT(MAX_INVERSIONS, conductor.get_chord_identity().inversion);

	// type modulation moves the base type within the range, and leaves the base type alone
	conductor.set_chord_type(CHORD::SUS2);
	conductor.set_chord_type_modulation(2, 0, 4);
	TEST_ASSERT_EQUAL_INT(CHORD::SEVENTH, conductor.get_chord_identity().type);
	TEST_ASSERT_EQUAL_INT(CHORD::SUS2, conductor.get_chord_type());
	conductor.set_chord_type_modulation(5, 0, 4);
	TEST_ASSERT_EQUAL_INT(CHORD::NINTH, conductor.get_chord_identity().type);
	conductor.set_chord_type_modulation(-5, 0, 4);
	TEST_ASSERT_EQUAL_INT(CHORD::TRIAD, conductor.get_chord_identity().type);
	// a base type outside the range is pulled into it first
	conductor.set_chord_type(CHORD::OCTAVE_1);
	conductor.set_chord_type_modulation(-1, 0, 4);
	TEST_ASSERT_EQUAL_INT(CHORD::SEVENTH, conductor.get_chord_identity().type);
	// no modulation: the type stays as it is, even outside the range
	conductor.set_chord_type_modulation(0, 0, 4);
	TEST_ASSERT_EQUAL_INT(CHORD::OCTAVE_1, conductor.get_chord_identity().type);
	conductor.set_chord_type(CHORD::NONE);
	conductor.set_chord_type_modulation(1, 0, 4);
	TEST_ASSERT_EQUAL_INT(CHORD::NONE, conductor.get_chord_identity().type);
	conductor.set_chord_type(CHORD::TRIAD);

	// back to zero gives the base chord again
	conductor.set_chord_type_modulation(0, 0, NUMBER_CHORDS - 1);
	TEST_ASSERT_EQUAL_INT(CHORD::TRIAD, conductor.get_chord_identity().type);
	conductor.set_chord_degree_offset(0);
	conductor.set_chord_inversion_offset(0);
	check_chord(conductor.get_chord_identity(), 1, 1);

	set_global_scale_identity_target(nullptr);
	set_global_chord_identity_target(nullptr);
}

void test_conductor_saves_base_chord() {
	Conductor conductor;
	conductor.setup_saveable_settings();
	conductor.set_chord_identity({ CHORD::TRIAD, 1, 0 });
	conductor.set_chord_type_modulation(2, 0, NUMBER_CHORDS - 1);
	conductor.set_chord_degree_offset(3);
	conductor.set_chord_inversion_offset(2);

	int chord_settings = 0;
	for (int index = 0; index < conductor.setting_count; ++index) {
		const char *line = conductor.settings[index].setting->get_line();
		if (std::strstr(line, "chord degree=") || std::strstr(line, "chord_degree=")) {
			TEST_ASSERT_EQUAL_STRING("1", std::strchr(line, '=') + 1);
			++chord_settings;
		}
		if (std::strstr(line, "chord type=") || std::strstr(line, "chord_type=")) {
			TEST_ASSERT_EQUAL_STRING("0", std::strchr(line, '=') + 1);
			++chord_settings;
		}
		if (std::strstr(line, "chord inversion=") || std::strstr(line, "chord_inversion=")) {
			TEST_ASSERT_EQUAL_STRING("0", std::strchr(line, '=') + 1);
			++chord_settings;
		}
	}
	TEST_ASSERT_EQUAL_INT(6, chord_settings);

	set_global_scale_identity_target(nullptr);
	set_global_chord_identity_target(nullptr);
}

// Chord mode uses the scale until there's a chord.
void test_conductor_quantise_without_chord() {
	Conductor conductor;
	conductor.set_global_quantise_mode(QUANTISE_MODE_CHORD);
	TEST_ASSERT_EQUAL_INT(62, conductor.get_quantiser().apply(61, conductor.get_harmony()));

	conductor.set_chord_identity({ CHORD::TRIAD, 1, 0 });
	TEST_ASSERT_EQUAL_INT(60, conductor.get_quantiser().apply(61, conductor.get_harmony()));

	set_global_scale_identity_target(nullptr);
	set_global_chord_identity_target(nullptr);
}

// Saved with the chord; loading a chord from an older file, without it, means not borrowed.
void test_conductor_borrowed_chord() {
	Conductor conductor;
	conductor.setup_saveable_settings();
	conductor.set_chord_identity({ CHORD::TRIAD, 6, 0, 5 });
	TEST_ASSERT_EQUAL_INT(8, conductor.get_chord_root());

	int degree = -1, borrowed = -1;
	for (int index = 0; index < conductor.setting_count; ++index) {
		const char *line = conductor.settings[index].setting->get_line();
		if (std::strstr(line, "Global chord degree="))
			degree = index;
		if (std::strstr(line, "Global chord borrowed from=5"))
			borrowed = index;
	}
	TEST_ASSERT_TRUE(degree >= 0);
	TEST_ASSERT_TRUE(borrowed > degree);
	conductor.settings[degree].setting->parse_key_value("Global chord degree", "6");
	TEST_ASSERT_EQUAL_INT(9, conductor.get_chord_root());
	conductor.settings[borrowed].setting->parse_key_value("Global chord borrowed from", "5");
	TEST_ASSERT_EQUAL_INT(8, conductor.get_chord_root());

	set_global_scale_identity_target(nullptr);
	set_global_chord_identity_target(nullptr);
}
