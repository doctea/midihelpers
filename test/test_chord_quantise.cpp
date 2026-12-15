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

// The scale reference scans MIDI pitches, independently of the production
// pitch-class arithmetic. Chord membership comes from the scale/chord tables,
// not from the chord-note helper being tested.
static bool scale_contains(int pitch, int root, int scale) {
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
	assert(quantise_pitch_to_scale(71, 0, 5) == 72);
	assert(quantise_pitch_to_scale(11, 0, 5) == 12);
	assert(quantise_pitch_to_scale(0, 4, 0) == 1);
	assert(quantise_pitch_to_scale(127, 0, 5) == 127);
	assert(quantise_pitch_to_scale(127, 0, 6) == 126);
	assert(quantise_pitch_to_scale(-1, 0, 0) == NOTE_OFF);
	assert(quantise_pitch_to_scale(-128, 0, 0) == NOTE_OFF);
	assert(quantise_pitch_to_scale(71, 0, 5, true) == 72);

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
				const int result = quantise_pitch_to_scale(pitch, root, scale);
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
				assert(quantise_pitch_to_scale(result, root, scale) == result);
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
			const int triad = get_quantise_pitch_chord_note(
				0,
				CHORD::TRIAD,
				tone,
				0,
				0,
				inversion,
				true,
				false
			);
			if (tone < 3)
				assert(triad == expected_triads[inversion][tone]);
			else
				assert(triad == NOTE_OFF);
			assert(
				get_quantise_pitch_chord_note(
					0,
					CHORD::SEVENTH,
					tone,
					0,
					0,
					inversion,
					true,
					false
				) == expected_sevenths[inversion][tone]
			);
			assert(
				get_quantise_pitch_chord_note(
					0,
					CHORD::NINTH,
					tone,
					0,
					0,
					inversion,
					true,
					false
				) == expected_ninths[inversion][tone]
			);
			const int legacy = get_quantise_pitch_chord_note(
				0,
				CHORD::SEVENTH,
				tone,
				0,
				0,
				inversion,
				false,
				false
			);
			const int raised = tone < inversion ? 12 : 0;
			assert(legacy == expected_sevenths[0][tone] + raised);
		}
	}
	// Inversion 4 of a triad raises all three tones, then the root again.
	assert(get_quantise_pitch_chord_note(0, CHORD::TRIAD, 0, 0, 0, 4) == 16);
	assert(get_quantise_pitch_chord_note(0, CHORD::TRIAD, 1, 0, 0, 4) == 19);
	assert(get_quantise_pitch_chord_note(0, CHORD::TRIAD, 2, 0, 0, 4) == 24);
	// A raised note above the MIDI ceiling is dropped.
	assert(get_quantise_pitch_chord_note(120, CHORD::TRIAD, 1, 0, 0, 1) == 127);
	assert(get_quantise_pitch_chord_note(120, CHORD::TRIAD, 2, 0, 0, 1) == NOTE_OFF);
	assert(get_quantise_pitch_chord_note(120, CHORD::TRIAD, 2, 0, 0) == 127);
	assert(get_quantise_pitch_chord_note(127, CHORD::TRIAD, 1, 0, 0) == NOTE_OFF);
}

static void test_effective_chord_degree() {
	assert(get_effective_chord_degree(-1) == -1);
	assert(get_effective_chord_degree(0) == 0);
	for (int degree = 1; degree <= PITCHES_PER_SCALE; ++degree)
		assert(get_effective_chord_degree(degree) == degree);
	assert(get_effective_chord_degree(8) == PITCHES_PER_SCALE);
	assert(get_effective_chord_degree(127) == PITCHES_PER_SCALE);

	chord_identity_t global_chord;
	set_global_chord_identity_target(&global_chord);
	assert(get_effective_chord_degree(-1) == -1);
	global_chord.degree = 5;
	assert(get_effective_chord_degree(-1) == 5);
	global_chord.degree = 8;
	assert(get_effective_chord_degree(-1) == PITCHES_PER_SCALE);
	set_global_chord_identity_target(nullptr);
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
								raised + get_quantise_pitch_chord_note(
									chord_root, type, tone, root, scale
								)
							);
							actual.push_back(
								get_quantise_pitch_chord_note(
									chord_root, type, tone, root, scale, inversion
								)
							);
						}
						std::sort(expected.begin(), expected.end());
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
	for (int pitch = 0; pitch < MIDI_NUM_NOTES; ++pitch) {
		assert(quantise_pitch_to_scale(pitch) == pitch);
		assert(quantise_pitch_to_scale(pitch, SCALE_GLOBAL_ROOT, 5) == pitch);
		assert(
			quantise_pitch_to_scale(pitch, 4)
			== quantise_pitch_to_scale(pitch, 4, SCALE_FIRST)
		);
		assert(
			quantise_pitch_to_chord(
				pitch,
				3,
				SCALE_GLOBAL_ROOT,
				SCALE_GLOBAL,
				explicit_chord
			) == pitch
		);
	}
	assert(quantise_get_root_pitch_for_degree(1, SCALE_GLOBAL_ROOT, 5) == NOTE_OFF);
	// An unresolved root of -1 must not be used in the arithmetic as if it were a real root.
	assert(get_quantise_pitch_chord_note(61, CHORD::TRIAD, 0, SCALE_GLOBAL_ROOT, 0) == NOTE_OFF);
	test_effective_chord_degree();
	test_text_buffers();
	test_scale_quantisation();
	test_chord_spelling();
	test_inversions_ascend();
	chord_identity_t chord;
	chord.type = CHORD::TRIAD;
	chord.degree = 1;
	chord.inversion = 0;

	// E minor: C at 72 must find the B at 71, not only B at 83.
	assert(quantise_pitch_to_chord(72, 3, 4, 5, chord) == 71);
	assert(quantise_pitch_to_chord(72, 0, 4, 5, chord) == NOTE_OFF);
	assert(quantise_pitch_to_chord(71, 0, 4, 5, chord) == 71);
	// C major: B at 71 must find the C in the next octave.
	assert(quantise_pitch_to_chord(71, 1, 0, 0, chord) == 72);
	assert(quantise_pitch_to_chord(66, 1, 0, 0, chord) == 67);
	assert(quantise_pitch_to_chord(66, 0, 0, 0, chord) == NOTE_OFF);
	assert(quantise_pitch_to_chord(0, 3, 11, 0, chord) == 3);
	assert(quantise_pitch_to_chord(127, 3, 8, 0, chord) == NOTE_OFF);
	assert(quantise_pitch_to_chord(127, 3, 9, 0, chord) == 124);

	for (int inversion = 0; inversion < 4; ++inversion) {
		chord.inversion = inversion;
		assert(quantise_pitch_to_chord(72, 3, 4, 5, chord, false) == 71);
		assert(quantise_pitch_to_chord(72, 3, 4, 5, chord, true) == 71);
	}

	assert(quantise_pitch_to_chord(-1, 3, 0, 0, chord) == NOTE_OFF);
	assert(quantise_pitch_to_chord(-128, 3, 0, 0, chord) == NOTE_OFF);
	for (int pitch = -128; pitch < 0; ++pitch) {
		assert(quantise_pitch_to_scale(pitch, 0, 0) == NOTE_OFF);
		assert(quantise_pitch_to_chord(pitch, 3, 0, 0, chord) == NOTE_OFF);
	}
	chord.inversion = 0;
	assert(quantise_pitch_to_chord(62, 3, 0, 0, chord) == 64);
	chord.degree = 0;
	assert(quantise_pitch_to_chord(61, 3, 0, 0, chord) == 61);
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
					int distances[MIDI_NUM_NOTES];
					for (int pitch = 0; pitch < MIDI_NUM_NOTES; ++pitch) {
						distances[pitch] = MIDI_NUM_NOTES;
						for (int candidate = 0; candidate < MIDI_NUM_NOTES; ++candidate) {
							if (chord_pitches[candidate % 12]) {
								const int distance = std::abs(candidate - pitch);
								if (distance < distances[pitch])
									distances[pitch] = distance;
							}
						}
					}
					for (int inversion = 0; inversion < 4; ++inversion) {
						chord.inversion = inversion;
						for (int pitch = 0; pitch < MIDI_NUM_NOTES; ++pitch) {
							for (int tolerance : tolerances) {
								const int result = quantise_pitch_to_chord(
									pitch, tolerance, root, scale, chord
								);
								const bool dropped = distances[pitch] > tolerance;
								if (
									(dropped && result != NOTE_OFF)
									|| (!dropped && (
										result < 0
										|| result >= MIDI_NUM_NOTES
										|| !chord_pitches[result % 12]
										|| std::abs(result - pitch) != distances[pitch]
									))
								) {
									std::fprintf(
										stderr,
										"Chord root=%d scale=%d degree=%d type=%d "
										"inv=%d pitch=%d tol=%d: distance=%d, got %d\n",
										root,
										scale,
										degree,
										type,
										inversion,
										pitch,
										tolerance,
										distances[pitch],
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

	scale_identity_t global_scale;
	global_scale.root_note = 4;
	global_scale.scale_number = 5;
	chord_identity_t global_chord;
	global_chord.degree = 1;
	global_chord.type = CHORD::TRIAD;
	global_chord.inversion = 2;
	set_global_scale_identity_target(&global_scale);
	set_global_chord_identity_target(&global_chord);
	chord_identity_t inherited_chord = { CHORD::GLOBAL, -1, -1 };
	for (int pitch = 0; pitch < MIDI_NUM_NOTES; ++pitch) {
		assert(
			quantise_pitch_to_scale(pitch)
			== quantise_pitch_to_scale(pitch, 4, 5)
		);
		assert(
			quantise_pitch_to_chord(
				pitch, 3, SCALE_GLOBAL_ROOT, SCALE_GLOBAL, inherited_chord
			)
			== quantise_pitch_to_chord(pitch, 3, 4, 5, global_chord)
		);
	}

	global_chord.degree = 0;
	for (int pitch = 0; pitch < MIDI_NUM_NOTES; ++pitch) {
		assert(
			quantise_pitch_to_chord(
				pitch, 3, SCALE_GLOBAL_ROOT, SCALE_GLOBAL, inherited_chord
			) == pitch
		);
	}
	set_global_scale_identity_target(nullptr);
	set_global_chord_identity_target(nullptr);
	std::printf(
		"Quantisation checks passed: 53,760 scale cases and %lu chord cases.\n",
		checked
	);
}

#ifndef MIDIHELPERS_NATIVE_TEST
	int main() {
		test_quantisation();
	}
#endif
