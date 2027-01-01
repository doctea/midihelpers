#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>

#include "Arduino.h"
#include "scales.h"

#ifdef NDEBUG
	#error "Quantisation regressions require assertions enabled."
#endif

#ifndef MIDIHELPERS_NATIVE_TEST
	SerialStub Serial;
#endif

static harmony_t make_key(int root, int scale) {
	harmony_t harmony;
	harmony.scale.root_note = root;
	harmony.scale.scale_number = scale;
	return harmony;
}
static int snap_to_scale(int pitch, int root, int scale) {
	return snap_pitch(pitch, make_key(root, scale).scale_tones());
}
static int snap_to_chord(int pitch, int range, int root, int scale, chord_identity_t chord) {
	harmony_t harmony = make_key(root, scale);
	harmony.chord = chord;
	quantiser_t quantiser;
	quantiser.mode = QUANTISE_MODE_CHORD;
	quantiser.chord_range = range;
	return quantiser.apply(pitch, harmony);
}
static int chord_note(int pitch, int type, int tone, int root, int scale, int inversion = 0) {
	const chord_notes_t notes = make_key(root, scale).chord_on(pitch, type, inversion);
	if (tone >= notes.count)
		return NOTE_OFF;
	return notes.notes[tone];
}

// The scale reference scans MIDI pitches, independently of the production
// pitch-class arithmetic. Chord membership comes from the scale/chord tables,
// not from the chord-note helper being tested.
static bool scale_contains(int pitch, int root, int scale) {
	static const std::vector<int> extra_scales_expected[] = {
		{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 },
		{ 0, 2, 4, 7, 9 },              // major pentatonic
		{ 0, 3, 5, 7, 10 },             // minor pentatonic
		{ 0, 3, 5, 6, 7, 10 },          // blues
		{ 0, 2, 4, 6, 8, 10 },          // whole tone
		{ 0, 1, 3, 4, 6, 7, 9, 10 }     // diminished
	};
	if (scale >= 35) {
		for (int interval : extra_scales_expected[scale - 35])
			if (pitch % 12 == (root + interval) % 12)
				return true;
		return false;
	}
	for (int degree = 0; degree < PITCHES_PER_SCALE; ++degree) {
		if (
			pitch % 12
			== (root + scales[scale]->valid_chromatic_pitches[degree]) % 12
		) {
			return true;
		}
	}
	return false;
}

static void test_scale_quantisation() {
	assert(snap_to_scale(71, 0, 5) == 72);
	assert(snap_to_scale(11, 0, 5) == 12);
	assert(snap_to_scale(0, 4, 0) == 1);
	assert(snap_to_scale(127, 0, 5) == 127);
	assert(snap_to_scale(127, 0, 6) == 126);
	assert(snap_to_scale(-1, 0, 0) == NOTE_OFF);
	assert(snap_to_scale(-128, 0, 0) == NOTE_OFF);

	for (int root = 0; root < 12; ++root) {
		for (int scale = 0; scale < static_cast<int>(NUMBER_SCALES); ++scale) {
			for (int pitch = 0; pitch < MIDI_NUM_NOTES; ++pitch) {
				int expected = NOTE_OFF;
				for (int candidate = pitch; candidate < MIDI_NUM_NOTES; ++candidate) {
					if (scale_contains(candidate, root, scale)) {
						expected = candidate;
						break;
					}
				}
				if (expected == NOTE_OFF) {
					for (int candidate = pitch - 1; candidate >= 0; --candidate) {
						if (scale_contains(candidate, root, scale)) {
							expected = candidate;
							break;
						}
					}
				}
				const int result = snap_to_scale(pitch, root, scale);
				if (result != expected) {
					std::fprintf(
						stderr,
						"Scale root=%d scale=%d pitch=%d: expected %d, got %d\n",
						root,
						scale,
						pitch,
						expected,
						result
					);
					std::abort();
				}
				assert(snap_to_scale(result, root, scale) == result);
			}
		}
	}
}

static void test_chord_spelling() {
	const int expected_triads[4][3] = {
		{ 0, 4, 7 }, { 4, 7, 12 }, { 7, 12, 16 }, { 12, 16, 19 }
	};
	const int expected_sevenths[4][4] = {
		{ 0, 4, 7, 11 }, { 4, 7, 11, 12 },
		{ 7, 11, 12, 16 }, { 11, 12, 16, 19 }
	};
	// C E B D: raising the C puts it between the B and the D.
	const int expected_ninths[4][4] = {
		{ 0, 4, 11, 14 }, { 4, 11, 12, 14 },
		{ 11, 12, 14, 16 }, { 12, 14, 16, 23 }
	};
	for (int inversion = 0; inversion < 4; ++inversion) {
		for (int tone = 0; tone < 4; ++tone) {
			const int triad = chord_note(0, CHORD::TRIAD, tone, 0, 0, inversion);
			if (tone < 3)
				assert(triad == expected_triads[inversion][tone]);
			else
				assert(triad == NOTE_OFF);
			assert(
				chord_note(0, CHORD::SEVENTH, tone, 0, 0, inversion)
				== expected_sevenths[inversion][tone]
			);
			assert(
				chord_note(0, CHORD::NINTH, tone, 0, 0, inversion)
				== expected_ninths[inversion][tone]
			);
		}
	}
	// Inversion 4 of a triad raises all three tones, then the root again.
	assert(chord_note(0, CHORD::TRIAD, 0, 0, 0, 4) == 16);
	assert(chord_note(0, CHORD::TRIAD, 1, 0, 0, 4) == 19);
	assert(chord_note(0, CHORD::TRIAD, 2, 0, 0, 4) == 24);
	// A raised note above the MIDI ceiling is dropped.
	assert(chord_note(120, CHORD::TRIAD, 1, 0, 0, 1) == 127);
	assert(chord_note(120, CHORD::TRIAD, 2, 0, 0, 1) == NOTE_OFF);
	assert(chord_note(120, CHORD::TRIAD, 2, 0, 0) == 127);
	assert(chord_note(127, CHORD::TRIAD, 1, 0, 0) == NOTE_OFF);
}

// The caller-buffer variants must match the original text without touching shared buffers.
static void test_text_buffers() {
	scale_identity_t scale;
	chord_identity_t chord = { CHORD::SEVENTH, 2, 1 };
	char name[CHORD_NAME_LENGTH];
	char roman[DEGREE_ROMAN_LENGTH];
	char pitch_string[PITCH_STRING_LENGTH];

	const char *shared_name = get_chord_name(scale, chord);
	const char *shared_roman = scale.get_degree_roman(chord);
	const char *shared_note = get_note_name_c(61);
	assert(std::strcmp(shared_name, " D Seven") == 0);
	assert(std::strcmp(shared_roman, "ii ") == 0);
	assert(get_chord_name(scale, chord, name, sizeof(name)) == name);
	assert(scale.get_degree_roman(chord, roman, sizeof(roman)) == roman);
	assert(std::strcmp(name, shared_name) == 0);
	assert(std::strcmp(roman, shared_roman) == 0);

	chord_instance_t instance;
	instance.set(CHORD::TRIAD, 60, 1, 100);
	instance.set_pitch(0, 64);
	instance.set_pitch(1, 67);
	instance.set_pitch(2, 72);
	assert(instance.get_pitch_string(pitch_string, sizeof(pitch_string)) == pitch_string);
	assert(std::strcmp(pitch_string, " C5  Triad:  E5, G5, C6,  _ inv1,ve=100") == 0);
	assert(instance.changed);
	assert(std::strcmp(instance.get_pitch_string(), pitch_string) == 0);

	// Writing other chords to our own buffers leaves the shared text alone.
	chord.degree = 7;
	for (int i = 0; i < 10; ++i) {
		get_chord_name(scale, chord, name, sizeof(name));
		scale.get_degree_roman(chord, roman, sizeof(roman));
		instance.get_pitch_string(pitch_string, sizeof(pitch_string));
	}
	assert(std::strcmp(name, " B Seven") == 0);
	assert(std::strcmp(shared_name, " D Seven") == 0);
	assert(std::strcmp(shared_roman, "ii ") == 0);
	assert(std::strcmp(shared_note, "C#5") == 0);

	char small[4];
	assert(std::strcmp(get_chord_name(scale, chord, small, sizeof(small)), " B ") == 0);

	for (int degree : { -1, 0, PITCHES_PER_SCALE + 1 }) {
		chord.degree = degree;
		assert(std::strcmp(get_chord_name(scale, chord), "---") == 0);
	}
	chord.degree = 1;
	chord.type = CHORD::NONE;
	assert(std::strcmp(get_chord_name(scale, chord), "---") == 0);
}

// Every inversion must be the root-position chord with its lowest tones raised, sorted.
static void test_inversions_ascend() {
	const int chord_root_octave = 48;
	for (int root = 0; root < 12; ++root) {
		for (int scale = 0; scale < static_cast<int>(NUMBER_SCALES); ++scale) {
			for (int degree = 0; degree < PITCHES_PER_SCALE; ++degree) {
				const int chord_root =
					chord_root_octave + root + scales[scale]->valid_chromatic_pitches[degree];
				for (int type = CHORD::TRIAD; type < CHORD::NONE; ++type) {
					const int num_tones = chords[type].num_tones;
					for (int inversion = 0; inversion <= num_tones; ++inversion) {
						std::vector<int> expected;
						std::vector<int> actual;
						for (int tone = 0; tone < num_tones; ++tone) {
							const int raised = tone < inversion ? 12 : 0;
							expected.push_back(
								raised + chord_note(chord_root, type, tone, root, scale)
							);
						}
						std::sort(expected.begin(), expected.end());
						// inverted octave chords have two tones on one pitch, which comes back once
						expected.erase(
							std::unique(expected.begin(), expected.end()),
							expected.end()
						);
						for (int note : make_key(root, scale).chord_on(chord_root, type, inversion))
							actual.push_back(note);
						assert(actual == expected);
					}
				}
			}
		}
	}
}

void test_quantisation() {
	set_global_scale_identity_target(nullptr);
	set_global_chord_identity_target(nullptr);
	chord_identity_t explicit_chord = { CHORD::TRIAD, 1, 0 };
	// with no root anywhere, every note is allowed
	for (int pitch = 0; pitch < MIDI_NUM_NOTES; ++pitch) {
		assert(snap_to_scale(pitch, SCALE_GLOBAL_ROOT, 5) == pitch);
		assert(snap_to_chord(pitch, 3, SCALE_GLOBAL_ROOT, 0, explicit_chord) == pitch);
	}
	assert(make_key(SCALE_GLOBAL_ROOT, 5).degree_pitch(1) == NOTE_OFF);
	// An unresolved root of -1 must not be used in the arithmetic as if it were a real root.
	assert(chord_note(61, CHORD::TRIAD, 0, SCALE_GLOBAL_ROOT, 0) == NOTE_OFF);
	test_text_buffers();
	test_scale_quantisation();
	test_chord_spelling();
	test_inversions_ascend();
	chord_identity_t chord;
	chord.type = CHORD::TRIAD;
	chord.degree = 1;
	chord.inversion = 0;

	// E minor: C at 72 must find the B at 71, not only B at 83.
	assert(snap_to_chord(72, 3, 4, 5, chord) == 71);
	assert(snap_to_chord(72, 0, 4, 5, chord) == NOTE_OFF);
	assert(snap_to_chord(71, 0, 4, 5, chord) == 71);
	// C major: B at 71 must find the C in the next octave.
	assert(snap_to_chord(71, 1, 0, 0, chord) == 72);
	assert(snap_to_chord(66, 1, 0, 0, chord) == 67);
	assert(snap_to_chord(66, 0, 0, 0, chord) == NOTE_OFF);
	assert(snap_to_chord(0, 3, 11, 0, chord) == 3);
	assert(snap_to_chord(127, 3, 8, 0, chord) == NOTE_OFF);
	assert(snap_to_chord(127, 3, 9, 0, chord) == 124);

	for (int inversion = 0; inversion < 4; ++inversion) {
		chord.inversion = inversion;
		assert(snap_to_chord(72, 3, 4, 5, chord) == 71);
	}

	assert(snap_to_chord(-1, 3, 0, 0, chord) == NOTE_OFF);
	assert(snap_to_chord(-128, 3, 0, 0, chord) == NOTE_OFF);
	for (int pitch = -128; pitch < 0; ++pitch) {
		assert(snap_to_scale(pitch, 0, 0) == NOTE_OFF);
		assert(snap_to_chord(pitch, 3, 0, 0, chord) == NOTE_OFF);
	}
	chord.inversion = 0;
	assert(snap_to_chord(62, 3, 0, 0, chord) == 64);
	chord.degree = 0;       // no chord: uses the scale
	assert(snap_to_chord(61, 3, 0, 0, chord) == 62);
	chord.degree = 1;

	const int tolerances[] = { 0, 1, 3, 12 };
	unsigned long checked = 0;
	for (int root = 0; root < 12; ++root) {
		for (int scale = 0; scale < static_cast<int>(NUMBER_SCALES); ++scale) {
			for (int degree = 1; degree <= PITCHES_PER_SCALE; ++degree) {
				chord.degree = degree;
				for (int type = CHORD::TRIAD; type < CHORD::NONE; ++type) {
					chord.type = type;
					bool chord_pitches[12] = {};
					for (int tone = 0; tone < chords[type].num_tones; ++tone) {
						const int scale_degree =
							(degree - 1 + chords[type].degree_number[tone])
							% PITCHES_PER_SCALE;
						chord_pitches[
							(root + scales[scale]->valid_chromatic_pitches[scale_degree])
							% 12
						] = true;
					}
					// the nearest chord tone, and the higher of two that are equally near
					int nearest[MIDI_NUM_NOTES];
					for (int pitch = 0; pitch < MIDI_NUM_NOTES; ++pitch) {
						nearest[pitch] = -MIDI_NUM_NOTES;
						for (int candidate = 0; candidate < MIDI_NUM_NOTES; ++candidate) {
							if (
								chord_pitches[candidate % 12]
								&& std::abs(candidate - pitch) <= std::abs(nearest[pitch] - pitch)
							)
								nearest[pitch] = candidate;
						}
					}
					for (int inversion = 0; inversion < 4; ++inversion) {
						chord.inversion = inversion;
						for (int pitch = 0; pitch < MIDI_NUM_NOTES; ++pitch) {
							for (int tolerance : tolerances) {
								const int result = snap_to_chord(
									pitch, tolerance, root, scale, chord
								);
								int expected = nearest[pitch];
								if (std::abs(expected - pitch) > tolerance)
									expected = NOTE_OFF;
								if (result != expected) {
									std::fprintf(
										stderr,
										"Chord root=%d scale=%d degree=%d type=%d "
										"inv=%d pitch=%d tol=%d: expected %d, got %d\n",
										root,
										scale,
										degree,
										type,
										inversion,
										pitch,
										tolerance,
										expected,
										result
									);
									std::abort();
								}
								++checked;
							}
						}
					}
				}
			}
		}
	}

	// settings left at "global" follow the shared key and chord
	scale_identity_t global_scale;
	global_scale.root_note = 4;
	global_scale.scale_number = 5;
	chord_identity_t global_chord = { CHORD::TRIAD, 1, 2 };
	set_global_scale_identity_target(&global_scale);
	set_global_chord_identity_target(&global_chord);
	const harmony_t inherited = harmony_setting_t().resolve(get_global_harmony());
	assert(inherited.scale.root_note == 4);
	assert(inherited.scale.scale_number == 5);
	assert(!inherited.chord.diff(global_chord));
	global_chord.degree = 0;
	assert(!harmony_setting_t().resolve(get_global_harmony()).has_chord());
	set_global_scale_identity_target(nullptr);
	set_global_chord_identity_target(nullptr);
	std::printf(
		"Quantisation checks passed: 62,976 scale cases and %lu chord cases.\n",
		checked
	);
}

#ifndef MIDIHELPERS_NATIVE_TEST
	int main() {
		test_quantisation();
	}
#endif
