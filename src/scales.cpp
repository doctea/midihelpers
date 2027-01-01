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
};

const scale_t *scales[] = {
	&scale_table[0], &scale_table[1], &scale_table[2], &scale_table[3], &scale_table[4], &scale_table[5], &scale_table[6],
	&scale_table[7], &scale_table[8], &scale_table[9], &scale_table[10], &scale_table[11], &scale_table[12], &scale_table[13],
	&scale_table[14], &scale_table[15], &scale_table[16], &scale_table[17], &scale_table[18], &scale_table[19], &scale_table[20],
	&scale_table[21], &scale_table[22], &scale_table[23], &scale_table[24], &scale_table[25], &scale_table[26], &scale_table[27],
	&scale_table[28], &scale_table[29], &scale_table[30], &scale_table[31], &scale_table[32], &scale_table[33], &scale_table[34],
};

//#define NUMBER_SCALES ((sizeof(scales)/sizeof(scale_t)))    // uses size of real scales[] array, ie existant scales, rather than the SCALE enum (which has an extra value to represent GLOBAL)
const size_t NUMBER_SCALES = sizeof(scales)/sizeof(scale_t*);

const scale_index_t scale_smooth_order[] = {
	29, 26, 19, 33, 23,  9,  3, 10, 24, 17, 31, 21,  7,  0, 14, 28, 25, 11,
	 4, 18, 32, 22,  8,  2,  5,  1, 15, 12,  6, 13, 16, 30, 27, 20, 34,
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

int8_t get_global_scale_root() {
	if (global_scale_identity!=nullptr)
		return global_scale_identity->root_note;
	return SCALE_GLOBAL_ROOT;
}
scale_index_t get_global_scale_type() {
	if (global_scale_identity!=nullptr)
		return global_scale_identity->scale_number;
	return SCALE_GLOBAL;
}

scale_identity_t *get_global_scale_identity() {
	return global_scale_identity;
}

void set_global_chord_identity_target(chord_identity_t *chord_identity) {
	global_chord_identity = chord_identity;
}

chord_identity_t get_global_chord_identity() {
	if (global_chord_identity!=nullptr)
		return *global_chord_identity;
	return {CHORD::TRIAD, -1, 0};
}

harmony_t get_global_harmony() {
	harmony_t harmony;
	harmony.scale.root_note = get_global_scale_root();
	harmony.scale.scale_number = get_effective_scale_type(SCALE_GLOBAL);
	harmony.chord = get_global_chord_identity();
	return harmony;
}

int8_t get_global_chord_degree() {
	if (global_chord_identity!=nullptr)
		return global_chord_identity->degree;
	return -1;
}
// Resolve -1 to the global degree. 0 means no chord; degrees above the scale are clamped to the last one.
int8_t get_effective_chord_degree(int8_t chord_degree) {
	if (chord_degree == -1) // CHORD_GLOBAL_DEGREE
		chord_degree = get_global_chord_degree();
	if (chord_degree == -1) // no global chord is set
		return -1;

	return constrain(chord_degree, 0, PITCHES_PER_SCALE);
}
CHORD::Type get_effective_chord_type(CHORD::Type chord_type) {
	if (chord_type==CHORD::GLOBAL)
		chord_type = get_global_chord_identity().type;
	if (chord_type==CHORD::GLOBAL)
		chord_type = CHORD::TRIAD;
	return chord_type;
}
int8_t get_effective_chord_inversion(int8_t inversion) {
	if (inversion==CHORD_GLOBAL_INVERSION)
		return get_global_chord_identity().inversion;
	return inversion;
}
  

// check the passed-in root note to see if we should use global setting - return global setting if so, otherwise return passed-in root note
int8_t get_effective_scale_root(int8_t scale_root) {
	if (scale_root==SCALE_GLOBAL_ROOT)
		scale_root = get_global_scale_root();
	return scale_root;
}

// check the passed-in scale type to see if we should use global setting - return global setting if so, otherwise return passed-in scale type
scale_index_t get_effective_scale_type(scale_index_t scale_number) {
	if (scale_number==SCALE_GLOBAL)
		scale_number = get_global_scale_type();
	if (scale_number==SCALE_GLOBAL)
		scale_number = SCALE_FIRST;
	return scale_number;
}

// ── The older functions, on top of harmony_t ───────────────────────────
static harmony_t resolve_harmony(
	int8_t scale_root,
	scale_index_t scale_number,
	chord_identity_t chord = { CHORD::NONE, 0, 0 }
) {
	harmony_setting_t setting;
	setting.scale.root_note = scale_root;
	setting.scale.scale_number = scale_number;
	setting.chord = chord;
	return setting.resolve(get_global_harmony());
}

int8_t quantise_get_root_pitch_for_degree(int8_t degree, int8_t scale_root, scale_index_t scale_number) {
	return resolve_harmony(scale_root, scale_number).degree_pitch(degree);
}

PROGMEM
int8_t quantise_pitch_to_scale(
	int8_t pitch, 
	int8_t scale_root, 
	scale_index_t scale_number, 
	bool debug
) {
	// with no root anywhere, scale_tones() is every note, so the pitch comes back as it is
	const int8_t result = snap_pitch(pitch, resolve_harmony(scale_root, scale_number).scale_tones());
	if (debug)
		Serial_printf("quantise_pitch_to_scale(%i) -> %i\n", pitch, result);
	return result;
}

PROGMEM
int8_t quantise_pitch_to_chord(
	int8_t pitch, 
	int8_t quantised_to_nearest_tolerance, 
	int8_t scale_root, 
	scale_index_t scale_number, 
	chord_identity_t chord_identity, 
	bool debug
) {
	if (!is_valid_note(pitch))
		return NOTE_OFF;

	harmony_t harmony = resolve_harmony(scale_root, scale_number, chord_identity);
	if (harmony.scale.root_note == SCALE_GLOBAL_ROOT || harmony.chord.degree <= 0)
		return pitch;
	if (harmony.chord.degree > PITCHES_PER_SCALE)
		harmony.chord.degree = PITCHES_PER_SCALE;

	if (quantised_to_nearest_tolerance < 0)
		quantised_to_nearest_tolerance = 0;
	const int8_t result = snap_pitch(
		pitch,
		harmony.chord_tones(),
		snap_t::NEAREST,
		quantised_to_nearest_tolerance
	);
	if (debug)
		Serial_printf("quantise_pitch_to_chord(%i, tolerance %i) -> %i\n", pitch, quantised_to_nearest_tolerance, result);
	return result;
}

// find the Nth note of a given chord in a given scale
int8_t get_quantise_pitch_chord_note(
	int8_t chord_root, 
	CHORD::Type chord_number, 
	int8_t note_of_chord,   // zero-based
	int8_t scale_root, 
	scale_index_t scale_number, 
	int inversion, 
	bool reorder_notes,
	bool debug
) {
	// GLOBAL (-1) and NONE (8) aren't rows of chords[], so resolve and check before indexing it
	chord_number = get_effective_chord_type(chord_number);
	if (chord_number < 0 || chord_number >= CHORD::NONE)
		return NOTE_OFF;
	if (note_of_chord < 0 || note_of_chord >= chords[chord_number].num_tones)
		return NOTE_OFF;

	const harmony_t harmony = resolve_harmony(scale_root, scale_number);
	const int degree = harmony.degree_of(chord_root);
	if (degree == 0)    // the root isn't in the scale
		return NOTE_OFF;

	int steps[PITCHES_PER_CHORD];
	get_chord_steps(chord_number, inversion, steps);
	int step = steps[note_of_chord];
	if (!reorder_notes) {
		// raise the same notes, but leave them in chord-spelling order
		step = chords[chord_number].degree_number[note_of_chord];
		if (inversion > note_of_chord)
			step += PITCHES_PER_SCALE;
	}

	const int result = chord_root + harmony.get_interval_above_degree(degree, step);
	if (debug)
		Serial_printf("get_quantise_pitch_chord_note(%i, type %i, note %i) -> %i\n", chord_root, chord_number, note_of_chord, result);
	if (result > MIDI_MAX_NOTE)
		return NOTE_OFF;
	return result;
}


void print_scale(int8_t root_note, scale_index_t scale_number) {
	root_note = get_effective_scale_root(root_note);
	scale_number = get_effective_scale_type(scale_number);
	//Serial.printf("Scale %s (%i) starting at %s (%i):\t", scales[scale_number]->label, scale_number, get_note_name_c(root_note), root_note);
	Serial_printf("Pattern %s (%s) in mode #%i (%s), starting on note %s (%i):\t",
		scales[scale_number]->pattern->label, 
		scales[scale_number]->pattern->interval_pattern,
		scales[scale_number]->rotation+1, 
		scales[scale_number]->label, 
		get_note_name_c(root_note), 
		root_note
	);
	for (int i = 0 ; i < PITCHES_PER_SCALE ; i++) {
		int note = root_note + scales[scale_number]->valid_chromatic_pitches[i];
		Serial_printf("%-3s ", get_note_name_c(note));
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
	const int scale_number = scale.scale_number;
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
	int8_t chord_root = scale.root_note + scales[scale.scale_number]->valid_chromatic_pitches[chord.degree-1];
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

						int n;
						for (size_t x = 0 ; x < PITCHES_PER_CHORD && ((n = get_quantise_pitch_chord_note(instance.chord_root, instance.chord.type, x, root, (scale_index_t)i, instance.chord.inversion, true, debug)) >= 0) ; x++) {
							instance.set_pitch(x, n);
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
	Serial_printf("Outputting all chords in the current scale %s - %s...\n", get_note_name_c(get_global_scale_root()), scales[get_global_scale_type()]->label);
	for (int i = 0 ; i < PITCHES_PER_SCALE ; i++) {
		chord_identity_t chord;
		chord.degree = i+1;
		chord.inversion = 0;
		Serial_printf("For scale degree %i: %s\n", i+1, get_note_name_c(scales[get_global_scale_type()]->valid_chromatic_pitches[i]));
		for (CHORD::Type t = 0 ; t < CHORD::NONE ; t++) {
			chord.type = t;

			for (unsigned int inversion = 0 ; inversion <= last_inversion ; inversion++) {
				chord.inversion = inversion;

				chord_instance_t instance;
				instance.set_from_chord_identity(chord, get_global_scale_root(), get_global_scale_type());

				int n;
				for (size_t x = 0 ; x < PITCHES_PER_CHORD && ((n = get_quantise_pitch_chord_note(instance.chord_root, instance.chord.type, x, get_global_scale_root(), get_global_scale_type(), instance.chord.inversion, true, debug)) >= 0) ; x++) {
					instance.set_pitch(x, n);
				}

				Serial_printf("\tChord %i:\t %s, inversion %i\t", i+1, chords[instance.chord.type].label, chord.inversion);
				Serial_printf("\tNotes:\t%s\n", instance.get_pitch_string());
			}
		}
		Serial_println("----");
	}
}

#endif