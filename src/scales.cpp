#ifdef ENABLE_SCALES

#ifdef ARDUINO
#include "shared_debug.h"
	#include <Arduino.h>
#else
	#include <cinttypes>
#endif

#include "scales.h"

// The tables are worked out at compile time, so they live in flash and take no heap.
static constexpr scale_pattern_t make_scale_pattern(int pattern, const char *label, const char *interval_pattern) {
	scale_pattern_t result { label, interval_pattern, {} };
	for (int i = 0 ; i < PITCHES_PER_SCALE ; i++)
		result.steps[i] = scale_pattern_steps[pattern][i];
	return result;
}

static constexpr scale_pattern_t scale_pattern_table[NUMBER_SCALE_PATTERNS] = {
	make_scale_pattern(0, "0. Natural", "w w h w w w h"),
	make_scale_pattern(1, "1. Melodic", "w h w w w w h"),
	make_scale_pattern(2, "2. Harmonic Major", "w w h w h + h"),
	make_scale_pattern(3, "3. Harmonic Minor", "w h w w h + h"),
	make_scale_pattern(4, "4. Byzantine", "h + h w h + h"),            // " this scale is commonly represented with the first and last half step each being represented with quarter tones:"
};

// The scales without seven notes. steps are those of the scale that the chords come from.
static constexpr scale_pattern_t make_extra_pattern(int extra, const char *label, const char *interval_pattern) {
	scale_pattern_t result { label, interval_pattern, {} };
	const int chord_scale = extra_scales[extra].chord_scale;
	for (int i = 0 ; i < PITCHES_PER_SCALE ; i++)
		result.steps[i] = scale_pattern_steps[chord_scale / PITCHES_PER_SCALE][(chord_scale + i) % PITCHES_PER_SCALE];
	return result;
}
static constexpr scale_pattern_t extra_pattern_table[NUMBER_EXTRA_SCALES] = {
	make_extra_pattern(0, "Chromatic", "h h h h h h h h h h h h"),
	make_extra_pattern(1, "Pentatonic", "w w + w +"),
	make_extra_pattern(2, "Pentatonic", "+ w w + w"),
	make_extra_pattern(3, "Blues", "+ w h h + w"),
	make_extra_pattern(4, "Symmetric", "w w w w w w"),
	make_extra_pattern(5, "Symmetric", "h w h w h w h w"),
};

const scale_pattern_t *scale_patterns[] = {
	&scale_pattern_table[0],
	&scale_pattern_table[1],
	&scale_pattern_table[2],
	&scale_pattern_table[3],
	&scale_pattern_table[4],
};

static constexpr scale_t make_scale(int scale_number, const char *label) {
	scale_t result { label, &scale_pattern_table[scale_number / PITCHES_PER_SCALE], scale_number % PITCHES_PER_SCALE, {} };
	for (int step = 0 ; step < PITCHES_PER_SCALE ; step++)
		result.valid_chromatic_pitches[step] = get_scale_step_interval(scale_number, step);
	return result;
}

static constexpr scale_t make_extra_scale(int extra, const char *label) {
	scale_t result { label, &extra_pattern_table[extra], 0, {} };
	for (int step = 0 ; step < PITCHES_PER_SCALE ; step++)
		result.valid_chromatic_pitches[step] = get_scale_step_interval(NUMBER_SCALE_MODES + extra, step);
	return result;
}

static constexpr scale_t scale_table[NUMBER_SCALE_INDEXES] = {
	make_scale(0, "Ionian"),
	make_scale(1, "Dorian"),
	make_scale(2, "Phrygian"),
	make_scale(3, "Lydian"),
	make_scale(4, "Mixolydian"),
	make_scale(5, "Aeolian"),
	make_scale(6, "Locrian"),

	make_scale(7, "Melodic Minor"),
	make_scale(8, "Dorian.b2"),
	make_scale(9, "Lydian.aug"),
	make_scale(10, "Lydian.dom"),
	make_scale(11, "Mixolydian.b6"),
	make_scale(12, "Locrian.#2"),
	make_scale(13, "Superlocrian"),

	make_scale(14, "Harm. Major"),
	make_scale(15, "Dorian.b5"),
	make_scale(16, "Phrygian.b4"),
	make_scale(17, "Lydian.b3"),
	make_scale(18, "Mixolydian.b2"),
	make_scale(19, "Lydian.Aug.#2"),
	make_scale(20, "Locrian.bb7"),

	make_scale(21, "Harm. Minor"),
	make_scale(22, "Locrian.#6"),
	make_scale(23, "Ionian.#5"),
	make_scale(24, "Dorian.#4"),
	make_scale(25, "Phrygian dom"),
	make_scale(26, "Lydian.#2"),
	make_scale(27, "Superlocrian.bb7"),

	make_scale(28, "Double harm.maj"),
	make_scale(29, "Lydian.#2.#6"),
	make_scale(30, "Ultraphrygian"),
	make_scale(31, "Hungarian minor"),
	make_scale(32, "Oriental"),
	make_scale(33, "Ionian.#2.#5"),
	make_scale(34, "Locrian.b3.bb7"),

	make_extra_scale(0, "Chromatic"),
	make_extra_scale(1, "Major pentatonic"),
	make_extra_scale(2, "Minor pentatonic"),
	make_extra_scale(3, "Blues"),
	make_extra_scale(4, "Whole tone"),
	make_extra_scale(5, "Diminished"),
};

const scale_t *scales[] = {
	&scale_table[0], &scale_table[1], &scale_table[2], &scale_table[3], &scale_table[4], &scale_table[5], &scale_table[6],
	&scale_table[7], &scale_table[8], &scale_table[9], &scale_table[10], &scale_table[11], &scale_table[12], &scale_table[13],
	&scale_table[14], &scale_table[15], &scale_table[16], &scale_table[17], &scale_table[18], &scale_table[19], &scale_table[20],
	&scale_table[21], &scale_table[22], &scale_table[23], &scale_table[24], &scale_table[25], &scale_table[26], &scale_table[27],
	&scale_table[28], &scale_table[29], &scale_table[30], &scale_table[31], &scale_table[32], &scale_table[33], &scale_table[34],
	&scale_table[35], &scale_table[36], &scale_table[37], &scale_table[38], &scale_table[39], &scale_table[40],
};

//#define NUMBER_SCALES ((sizeof(scales)/sizeof(scale_t)))    // uses size of real scales[] array, ie existant scales, rather than the SCALE enum (which has an extra value to represent GLOBAL)
const size_t NUMBER_SCALES = sizeof(scales)/sizeof(scale_t*);

const scale_index_t scale_smooth_order[] = {
	29, 26, 19, 33, 23,  9,  3, 10, 24, 17, 31, 21,  7,  0, 14, 28, 25, 11,
	 4, 18, 32, 22,  8,  2,  5,  1, 15, 12,  6, 13, 16, 30, 27, 20, 34,
	// these have different numbers of notes, so they come after
	36, 37, 38, 39, 40, 35,
};
const size_t NUMBER_SCALE_SMOOTH_ORDER = sizeof(scale_smooth_order)/sizeof(scale_smooth_order[0]);

scale_index_t get_scale_for_selector_position(size_t position) {
	#ifdef SCALE_SELECTOR_SMOOTH_ORDER
		if (NUMBER_SCALE_SMOOTH_ORDER == NUMBER_SCALES && position < NUMBER_SCALE_SMOOTH_ORDER)
			return scale_smooth_order[position];
	#endif
	return (scale_index_t)position;
}

static uint16_t pattern_pitch_mask(int root, const scale_pattern_t *pattern) {
	uint16_t mask = 0;
	int pitch = root;
	for (int i = 0 ; i < PITCHES_PER_SCALE ; i++) {
		mask |= 1u << (pitch % 12);
		pitch += pattern->steps[i];
	}
	return mask;
}

static uint16_t scale_pitch_mask(int root, const scale_t *scale) {
	uint16_t mask = 0;
	for (int i = 0 ; i < PITCHES_PER_SCALE ; i++)
		mask |= 1u << ((root + scale->valid_chromatic_pitches[i]) % 12);
	return mask;
}

// Each segment: Natural, Harm. Major, Byzantine on the family root, then Harm. Minor, Melodic a fourth up.
struct harmony_walk_step_t {
	uint8_t pattern;
	uint8_t root_offset;
};
static const harmony_walk_step_t harmony_walk_segment[] = {
	{ 0, 0 }, { 2, 0 }, { 4, 0 }, { 3, 5 }, { 1, 5 },
};
static const int HARMONY_WALK_SEGMENT_STEPS = sizeof(harmony_walk_segment)/sizeof(harmony_walk_segment[0]);
// Tonic offset from the family root at the start of each segment; repeats every 7 segments.
static const int8_t harmony_walk_segment_tonic[] = { 0, 7, 2, 9, 4, 11, 5 };

static void harmony_walk_state(int index, int &tonic, uint16_t &mask, const scale_pattern_t *&pattern) {
	index %= HARMONY_WALK_LENGTH;
	if (index < 0)
		index += HARMONY_WALK_LENGTH;

	const int segment = index / HARMONY_WALK_SEGMENT_STEPS;
	const int step = index % HARMONY_WALK_SEGMENT_STEPS;
	const int family_root = (segment * 5) % 12;

	tonic = (family_root + harmony_walk_segment_tonic[segment % 7]) % 12;
	mask = pattern_pitch_mask(family_root, scale_patterns[harmony_walk_segment[0].pattern]);
	for (int s = 1 ; s <= step ; s++) {
		const uint16_t next = pattern_pitch_mask(
			family_root + harmony_walk_segment[s].root_offset,
			scale_patterns[harmony_walk_segment[s].pattern]
		);
		if (!(next & (1u << tonic))) {
			const uint16_t added = next & ~mask;
			for (int p = 0 ; p < 12 ; p++) {
				if (added & (1u << p)) {
					tonic = p;
					break;
				}
			}
		}
		mask = next;
	}
	pattern = scale_patterns[harmony_walk_segment[step].pattern];
}

bool harmony_walk_get(int index, int8_t &root, scale_index_t &scale) {
	int tonic;
	uint16_t mask;
	const scale_pattern_t *pattern;
	harmony_walk_state(index, tonic, mask, pattern);

	for (size_t i = 0 ; i < NUMBER_SCALES ; i++) {
		if (scales[i]->pattern == pattern && scale_pitch_mask(tonic, scales[i]) == mask) {
			root = (int8_t)tonic;
			scale = (scale_index_t)i;
			return true;
		}
	}
	return false;
}

int harmony_walk_find_index(int8_t root, scale_index_t scale) {
	if (root < 0 || scale < 0 || (size_t)scale >= NUMBER_SCALES)
		return -1;
	root %= 12;

	static int8_t cached_root = -1;
	static scale_index_t cached_scale = SCALE_GLOBAL;
	static int cached_index = -1;
	if (root == cached_root && scale == cached_scale)
		return cached_index;

	const uint16_t target_mask = scale_pitch_mask(root, scales[scale]);
	int found = -1;
	for (int index = 0 ; index < HARMONY_WALK_LENGTH ; index++) {
		int tonic;
		uint16_t mask;
		const scale_pattern_t *pattern;
		harmony_walk_state(index, tonic, mask, pattern);
		if (tonic == root && mask == target_mask && pattern == scales[scale]->pattern) {
			found = index;
			break;
		}
	}

	cached_root = root;
	cached_scale = scale;
	cached_index = found;
	return found;
}

const char *harmony_walk_get_label(int index) {
	static char label[24];
	int8_t root;
	scale_index_t scale;
	if (!harmony_walk_get(index, root, scale))
		return "?";
	snprintf(label, sizeof(label), "%s %s", note_names[root], scales[scale]->label);
	return label;
}

//#define DEBUG_CHORDS

/*SCALE& operator++(SCALE& orig) {
  if (orig==static_cast<SCALE>(NUMBER_SCALES-1))
	orig = static_cast<SCALE>(0);
  else
	orig = static_cast<SCALE>(orig+1);
  return orig;
}
SCALE operator++(SCALE& orig, int) {
	SCALE rVal = orig;
	++orig;
	return rVal;
}
SCALE& operator--(SCALE& orig) {
  if (orig==static_cast<SCALE>(0))
	orig = static_cast<SCALE>(NUMBER_SCALES-1);
  else
	orig = static_cast<SCALE>(orig-1);
  return orig;
}
SCALE operator--(SCALE& orig, int) {
	SCALE rVal = orig;
	--orig;
	return rVal;
}*/

#ifdef ENABLE_SCREEN
	#include "menu.h"
	labelled_value_list_t<int8_t> degree_value_label_list(
		(labelled_value_t<int8_t>[]) {
		// { 0, "None" },
		// { 1, "Root" },
		// { 2, "Second" },
		// { 3, "Third" },
		// { 4, "Fourth" },
		// { 5, "Fifth" },
		// { 6, "Sixth" },
		// { 7, "Seventh" }
		{ 0, "None" },
		{ 1, "1st"  },
		{ 2, "2nd"  },
		{ 3, "3rd"  },
		{ 4, "4th"  },
		{ 5, "5th"  },
		{ 6, "6th"  },
		{ 7, "7th"  }
		}
	);
#endif

scale_identity_t *global_scale_identity = nullptr;
chord_identity_t *global_chord_identity = nullptr;

void set_global_scale_identity_target(scale_identity_t *scale) {
	global_scale_identity = scale;
}

scale_identity_t *get_global_scale_identity() {
	return global_scale_identity;
}

void set_global_chord_identity_target(chord_identity_t *chord_identity) {
	global_chord_identity = chord_identity;
}

harmony_t get_global_harmony() {
	harmony_t harmony;
	harmony.scale.root_note = SCALE_GLOBAL_ROOT;
	if (global_scale_identity != nullptr)
		harmony.scale = *global_scale_identity;
	if (harmony.scale.scale_number == SCALE_GLOBAL)
		harmony.scale.scale_number = SCALE_FIRST;
	if (global_chord_identity != nullptr)
		harmony.chord = *global_chord_identity;
	return harmony;
}

void print_scale(int8_t root_note, scale_index_t scale_number) {
	harmony_setting_t setting;
	setting.scale.root_note = root_note;
	setting.scale.scale_number = scale_number;
	const harmony_t harmony = setting.resolve(get_global_harmony());
	root_note = harmony.scale.root_note;
	scale_number = harmony.scale.scale_number;
	//Serial.printf("Scale %s (%i) starting at %s (%i):\t", scales[scale_number]->label, scale_number, get_note_name_c(root_note), root_note);
	Serial_printf("Pattern %s (%s) in mode #%i (%s), starting on note %s (%i):\t",
		scales[scale_number]->pattern->label, 
		scales[scale_number]->pattern->interval_pattern,
		scales[scale_number]->rotation+1, 
		scales[scale_number]->label, 
		get_note_name_c(root_note), 
		root_note
	);
	const pitch_set_t scale_tones = harmony.scale_tones();
	for (int i = 0 ; i < 12 ; i++) {
		if (scale_tones.contains(root_note + i))
			Serial_printf("%-3s ", get_note_name_c(root_note + i));
	}
	Serial_println();
}

void print_scale(int8_t root_note, scale_t scale) {
	//Serial.printf("Scale %s based on pattern %s:\t", scale.label, scale.pattern->label);
	Serial_printf("Pattern %s (%s) in mode #%i (%s), starting on note %s (%i):\t",
		scale.pattern->label, 
		scale.pattern->interval_pattern,
		scale.rotation+1, 
		scale.label, 
		get_note_name_c(root_note), 
		root_note
	);
	for (int i = 0 ; i < PITCHES_PER_SCALE ; i++) {
		int note = root_note + scale.valid_chromatic_pitches[i];
		Serial_printf("%-3s ", get_note_name_c(note));
	}
	Serial_println();
}

// Change return type and implementation
scale_pattern_t *make_scale_pattern_t_from_string(const char *scale_signature, const char *name) {
	scale_pattern_t* return_scale = new scale_pattern_t();
	return_scale->label = name;
	return_scale->interval_pattern = scale_signature;

	int idx = 1;
	int total_steps = 0;
	for (char *scale = (char*)scale_signature ; scale < scale_signature + strlen(scale_signature) ; scale++) {
		if (idx > PITCHES_PER_SCALE) {
			Serial_printf("make_scale_t_from_string: scale_signature[%i] = %c is too long!\n", scale - scale_signature, *scale);
			break;
		}
		if (*scale == ' ') continue;
		const char step_char = tolower(*scale);

		int next_step = 0;
		if (step_char == 'w') {
			next_step = 2;
		} else if (step_char == 'h') {
			next_step = 1;
		} else if (step_char == '+') {
			next_step = 3;
		} else {
			Serial_printf("make_scale_t_from_string: scale_signature[%i] = %c is invalid!\n", scale - scale_signature, *scale);
		}
		Debug_printf("index %i: input %c => step %i\n", idx, *scale, next_step);
		total_steps += next_step;
		if (idx==PITCHES_PER_SCALE && total_steps != 12) {
			Serial_printf("WARNING: scale does not correctly meet itself!  Reached %i, so it is off by %i.\n", total_steps, 12 - total_steps);
		} 
		//if (idx<PITCHES_PER_SCALE) {
			return_scale->steps[idx-1] = next_step;
		//}
		idx++;
	}

	/*if (rotation>0) {
	for (int i = 0 ; i < PITCHES_PER_SCALE ; i++) {
		return_scale->steps[i] = steps[(i + rotation) % PITCHES_PER_SCALE];
	}
	}*/

	/*for (int i = 1 ; i < PITCHES_PER_SCALE ; i++) {
	return_scale->valid_chromatic_pitches[i] = return_scale->valid_chromatic_pitches[i-1] + steps[i];
	}*/

	/*
	if (rotation>0) {
		scale_t tmp_scale;
		for (int i = 0 ; i < PITCHES_PER_SCALE ; i++) {
			int idx = (i + rotation) % PITCHES_PER_SCALE;
			tmp_scale.valid_chromatic_pitches[i] = return_scale->valid_chromatic_pitches[idx];
			Serial.printf("Rotating %i to %i\n", i, idx);
		}
		for (int i = 0 ; i < PITCHES_PER_SCALE ; i++) {
			return_scale->valid_chromatic_pitches[i] = (tmp_scale.valid_chromatic_pitches[i] - rotation);
		}
	}
	*/

	return return_scale;
}

scale_t *make_scale_t_from_pattern(const scale_pattern_t *scale_signature, const char *name, int rotation) {
	scale_t *return_scale = new scale_t { name, scale_signature, rotation };

	// Initialize first pitch
	return_scale->valid_chromatic_pitches[0] = 0;

	for (int i = 1 ; i < PITCHES_PER_SCALE ; i++) {
		return_scale->valid_chromatic_pitches[i] = return_scale->valid_chromatic_pitches[i-1] + scale_signature->steps[(i - 1 + rotation) % PITCHES_PER_SCALE];
	}

	return return_scale;
}

const char *get_chord_name(scale_identity_t scale, chord_identity_t chord, char *buffer, size_t buffer_size) {
	const int scale_number = chord.get_source_scale(scale.scale_number);
	if (
		chord.degree < 1
		|| chord.degree > PITCHES_PER_SCALE
		|| chord.type < 0
		|| chord.type >= CHORD::NONE
		|| scale_number < 0
		|| scale_number >= static_cast<int>(NUMBER_SCALES)
	) {
		snprintf(buffer, buffer_size, "---");
		return buffer;
	}

	// get the note name for the chord root
	int8_t chord_root = scale.root_note + scales[scale_number]->valid_chromatic_pitches[chord.degree-1];
	char root_name[NOTE_NAME_LENGTH];
	snprintf(
		buffer, 
		buffer_size, 
		"% 2s %s",
		format_note_name(root_name, sizeof(root_name), chord_root, 1, false), 
		chords[chord.type].label
	);
	return buffer;
}

const char *get_chord_name(scale_identity_t scale, chord_identity_t chord) {
	static char chord_name[CHORD_NAME_LENGTH];
	return get_chord_name(scale, chord, chord_name, sizeof(chord_name));
}


void dump_all_scales_and_chords(bool all_inversions, bool debug) {
	const unsigned int last_inversion = all_inversions ? MAX_INVERSIONS : 0;
	Serial_printf("Outputting all scales and chords...\n");
	for (unsigned int i = 0 ; i < NUMBER_SCALES ; i++) {
		for (unsigned int root = 0 ; root < 12 ; root++) {
			const scale_t *scale = scales[(scale_index_t)i];

			//Serial.printf("For %s with root %s: ", scale->pattern->label, get_note_name_c(root));
			print_scale(root, *scale);

			for (int j = 0 ; j < PITCHES_PER_SCALE ; j++) {
				chord_identity_t chord;
				chord.degree = j+1;
				chord.inversion = 0;
				for (CHORD::Type t = 0 ; t < CHORD::NONE ; t++) {
					chord.type = t;

					for (unsigned int inversion = 0 ; inversion <= last_inversion ; inversion++) {
						chord.inversion = inversion;

						chord_instance_t instance;
						instance.set_from_chord_identity(chord, root, (scale_index_t)i);

						harmony_t harmony;
						harmony.scale.root_note = root;
						harmony.scale.scale_number = i;
						harmony.chord = chord;
						const chord_notes_t notes = harmony.chord_notes();
						for (int x = 0 ; x < notes.count ; x++) {
							instance.set_pitch(x, notes.notes[x]);
						}

						Serial_printf("\tChord %i:\t %s, inversion %i\t", j+1, chords[instance.chord.type].label, chord.inversion);
						Serial_printf("\t%s\n", instance.get_pitch_string());
					}
				}
			}
			Serial_println("----");
		}
		Serial_printf("----\n");
	}
	Serial_printf("Done.");
}

void dump_all_scales() {
	Serial_printf("Outputting all scales...\n");
	for (unsigned int root = 0 ; root < 12 ; root++) {
		Serial_printf("For root %s:\n", get_note_name_c(root));
		for (unsigned int i = 0 ; i < NUMBER_SCALES ; i++) {
			const scale_t *scale = scales[(scale_index_t)i];
			print_scale(root, *scale);
		}
		Serial_printf("----\n");
	}
	Serial_printf("Done.");
}

void dump_all_chords(bool all_inversions, bool debug) {
	const unsigned int last_inversion = all_inversions ? MAX_INVERSIONS : 0;
	harmony_t harmony = get_global_harmony();
	const int8_t scale_root = harmony.scale.root_note;
	const scale_index_t scale_number = harmony.scale.scale_number;
	Serial_printf("Outputting all chords in the current scale %s - %s...\n", get_note_name_c(scale_root), scales[scale_number]->label);
	for (int i = 0 ; i < PITCHES_PER_SCALE ; i++) {
		chord_identity_t chord;
		chord.degree = i+1;
		chord.inversion = 0;
		Serial_printf("For scale degree %i: %s\n", i+1, get_note_name_c(scales[scale_number]->valid_chromatic_pitches[i]));
		for (CHORD::Type t = 0 ; t < CHORD::NONE ; t++) {
			chord.type = t;

			for (unsigned int inversion = 0 ; inversion <= last_inversion ; inversion++) {
				chord.inversion = inversion;

				chord_instance_t instance;
				instance.set_from_chord_identity(chord, scale_root, scale_number);

				harmony.chord = chord;
				const chord_notes_t notes = harmony.chord_notes();
				for (int x = 0 ; x < notes.count ; x++) {
					instance.set_pitch(x, notes.notes[x]);
				}

				Serial_printf("\tChord %i:\t %s, inversion %i\t", i+1, chords[instance.chord.type].label, chord.inversion);
				Serial_printf("\tNotes:\t%s\n", instance.get_pitch_string());
			}
		}
		Serial_println("----");
	}
}

#endif