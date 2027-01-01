#pragma once

// Keys, chords and quantising as plain values, with nothing global and no Arduino, menu or heap.
//
//   harmony_t harmony = { { SCALE_MAJOR, SCALE_ROOT_C }, { CHORD::SEVENTH, 5, 1 } };   // G7/B
//   for (int8_t note : harmony.chord_notes(4)) ...
//   int8_t snapped = snap_pitch(61, harmony.scale_tones());
//
// scales.h adds the scale names, the menu order, and the shared ("global") key and chord.

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

// the same as in midi_helpers.h, so that this header works without it
#ifndef NOTE_OFF
	#define NOTE_OFF -1
#endif

#define SCALE_ROOT_C       0
#define SCALE_ROOT_C_SHARP 1
#define SCALE_ROOT_D       2
#define SCALE_ROOT_D_SHARP 3
#define SCALE_ROOT_E       4
#define SCALE_ROOT_F       5
#define SCALE_ROOT_F_SHARP 6
#define SCALE_ROOT_G       7
#define SCALE_ROOT_G_SHARP 8
#define SCALE_ROOT_A       9
#define SCALE_ROOT_A_SHARP 10
#define SCALE_ROOT_B       11

#define PITCHES_PER_SCALE 7
#define PITCHES_PER_CHORD 4

#define SCALE_GLOBAL_ROOT (-1)

typedef int8_t scale_index_t;
#define SCALE_MAJOR 0
#define SCALE_FIRST SCALE_MAJOR
#define SCALE_GLOBAL (-1)

// ── Scale tables ────────────────────────────────────────────────────────
// A scale's number is its pattern's number times 7, plus its mode (the degree it starts from).
constexpr int NUMBER_SCALE_PATTERNS = 5;
constexpr int NUMBER_SCALE_MODES = NUMBER_SCALE_PATTERNS * PITCHES_PER_SCALE;
constexpr int8_t scale_pattern_steps[NUMBER_SCALE_PATTERNS][PITCHES_PER_SCALE] = {
	{ 2, 2, 1, 2, 2, 2, 1 },    // natural
	{ 2, 1, 2, 2, 2, 2, 1 },    // melodic
	{ 2, 2, 1, 2, 1, 3, 1 },    // harmonic major
	{ 2, 1, 2, 2, 1, 3, 1 },    // harmonic minor
	{ 1, 3, 1, 2, 1, 3, 1 },    // byzantine
};

// Scales that don't have seven notes, numbered on from the modes. Chords need a seven-note scale to be
// built from, so each of these borrows one: in C major pentatonic, notes are quantised to C D E G A, and
// the chords are those of C major.
struct extra_scale_t {
	uint16_t notes;             // the notes above the root, as in pitch_set_t
	scale_index_t chord_scale;  // the mode that its degrees and chords come from
};
constexpr int NUMBER_EXTRA_SCALES = 6;
constexpr extra_scale_t extra_scales[NUMBER_EXTRA_SCALES] = {
	{ 0xFFF, 0 },       // chromatic: major
	{ 0x295, 0 },       // major pentatonic: major
	{ 0x4A9, 5 },       // minor pentatonic: natural minor
	{ 0x4E9, 5 },       // blues: natural minor
	{ 0x555, 10 },      // whole tone: lydian dominant
	{ 0x6DB, 18 },      // diminished (half-whole): mixolydian flat 2
};
constexpr int NUMBER_SCALE_INDEXES = NUMBER_SCALE_MODES + NUMBER_EXTRA_SCALES;

// The seven-note scale that a scale's degrees and chords come from: itself, for a mode.
constexpr scale_index_t get_chord_scale(int scale_number) {
	if (scale_number >= NUMBER_SCALE_MODES)
		return extra_scales[scale_number - NUMBER_SCALE_MODES].chord_scale;
	return scale_number;
}

// Semitones from the scale's root to a step of its seven-note scale (0-based, below 7).
constexpr int8_t get_scale_step_interval(int scale_number, int step) {
	scale_number = get_chord_scale(scale_number);
	int interval = 0;
	for (int i = 0 ; i < step ; i++)
		interval += scale_pattern_steps[scale_number / PITCHES_PER_SCALE][(scale_number + i) % PITCHES_PER_SCALE];
	return interval;
}

// ── Chord shapes ────────────────────────────────────────────────────────
struct chord_t {
	const char *label;
	int8_t degree_number[PITCHES_PER_CHORD];
	int8_t num_tones = 3;
};

const chord_t chords[] = {
	{ "Triad",       { 0, 2, 4, NOTE_OFF  }, 3 },
	{ "Sus 2",       { 0, 1, 4, NOTE_OFF  }, 3 },
	{ "Sus 4",       { 0, 3, 4, NOTE_OFF  }, 3 },
	{ "Seven",       { 0, 2, 4,  6        }, 4 },
	{ "Ninth",       { 0, 2, 6,  8        }, 4 },
	{ "Oct+1",       { 0, 7, NOTE_OFF, NOTE_OFF }, 2 },
	{ "Oct+2",       { 0, 7, 14, NOTE_OFF }, 3 },
	{ "Oct+3",       { 0, 7, 14, 21       }, 4 },
};
#define NUMBER_CHORDS (sizeof(chords)/sizeof(chord_t))

// An inversion of -1 means the conductor's (global) chord inversion, as CHORD::GLOBAL does for the type.
#define CHORD_GLOBAL_INVERSION (-1)

namespace CHORD {
	// @@TODO: make this an enum class and update code accordingly
	typedef int Type;
	const int 
		GLOBAL = -1,
		TRIAD = 0,
		SUS2 = 1,
		SUS4 = 2,
		SEVENTH = 3,
		NINTH = 4,
		OCTAVE_1 = 5,
		OCTAVE_2 = 6,
		OCTAVE_3 = 7,
		NONE = 8;
};

// The scale steps above its root of each tone of a chord, lowest first. Returns how many there are.
// Inversion N raises the lowest N tones by an octave, which can put two tones of an octave chord on
// the same step.
int get_chord_steps(CHORD::Type type, int inversion, int steps[PITCHES_PER_CHORD]);

// Quantisation mode for note outputs and displays
// NONE: no quantisation, SCALE: quantise to scale, CHORD: quantise to chord
typedef enum quantise_mode_t : int8_t {
	QUANTISE_MODE_NONE = 0,
	QUANTISE_MODE_SCALE = 1,
	QUANTISE_MODE_CHORD = 2
} quantise_mode_t;

// A chord by its place in the key. degree is 1-7; 0 or -1 means no chord.
class chord_identity_t {
	public:
	CHORD::Type type = CHORD::TRIAD;
	int8_t degree = -1;     // 1-based 
	int8_t inversion = 0;
	// A borrowed chord is built from another scale on the key's root: in C major, degree 4 borrowed from
	// Aeolian (5) is F minor. SCALE_GLOBAL means it isn't borrowed, and comes from the key's own scale.
	scale_index_t borrowed_scale = SCALE_GLOBAL;
	//int8_t velocity = MIDI_MAX_VELOCITY;

	bool diff(chord_identity_t other) const {
		if (
			this->type!=other.type ||
			this->degree!=other.degree ||
			this->inversion!=other.inversion ||
			this->borrowed_scale!=other.borrowed_scale
		) return true;

		return false;
	}
	bool is_valid_chord() const {
		return this->degree>0;
	}
	bool is_borrowed() const {
		return this->borrowed_scale >= 0 && this->borrowed_scale < NUMBER_SCALE_INDEXES;
	}
	// The scale that the chord is built from, in a key with this scale.
	scale_index_t get_source_scale(scale_index_t key_scale) const {
		if (is_borrowed())
			return this->borrowed_scale;
		return key_scale;
	}

	const char *get_name() {
		if (type < 0 || type >= CHORD::NONE)    // GLOBAL and NONE aren't rows of chords[]
			return "---";
		return chords[type].label;
	}

	const char *get_inversion_label() {
		if (type == CHORD::NONE) return "---";
		if (type == CHORD::SEVENTH) {
			switch (inversion) {
				case 0: return "7  ";
				case 1: return "6/5";
				case 2: return "4/3";
				case 3: return "4/2";
				default: return "?";
			}
		} else {
			switch (inversion) {
				case 0: return "R  ";
				case 1: return "6  ";
				case 2: return "6/4";
				case 3: return "R+";
				default: return "?";
			}
		}
		return "?";
	}

};
// Buffer sizes for the text functions below, including the terminator.
#define DEGREE_ROMAN_LENGTH 6
#define CHORD_NAME_LENGTH   16
#define PITCH_STRING_LENGTH 40

class scale_identity_t {
	public:

	scale_index_t scale_number = 0;
	int_fast8_t root_note = SCALE_ROOT_C;

	private:
	int get_interval_above_degree(int degree, int scale_steps) const {
		if (degree < 1 || degree > PITCHES_PER_SCALE ||
			scale_number < 0 || scale_number >= NUMBER_SCALE_INDEXES) {
			return -1;
		}

		const int root_degree = degree - 1;
		const int target_degree = root_degree + scale_steps;
		return get_scale_step_interval(scale_number, target_degree % PITCHES_PER_SCALE)
			+ 12 * (target_degree / PITCHES_PER_SCALE)
			- get_scale_step_interval(scale_number, root_degree);
	}

	public:
	bool is_chord_major(int degree) {
		return get_interval_above_degree(degree, 2) == 4;
	}

	bool is_chord_diminished(int degree) {
		return get_interval_above_degree(degree, 2) == 3
			&& get_interval_above_degree(degree, 4) == 6;
	}

	// Writes to the caller's buffer, so it is safe from any core. Returns the buffer.
	// A borrowed chord whose root isn't the key's own gets a flat or sharp: in C major, A flat is "bVI".
	const char *get_degree_roman(chord_identity_t chord, char *buffer, size_t buffer_size) {
		if (
			chord.is_borrowed()
			&& get_interval_above_degree(chord.degree, 2) >= 0
			&& buffer_size > 1
		) {
			const int own_root = get_scale_step_interval(scale_number, chord.degree - 1);
			const int borrowed_root = get_scale_step_interval(chord.borrowed_scale, chord.degree - 1);
			scale_identity_t source = *this;
			source.scale_number = chord.borrowed_scale;
			chord.borrowed_scale = SCALE_GLOBAL;
			if (borrowed_root == own_root)
				return source.get_degree_roman(chord, buffer, buffer_size);
			buffer[0] = borrowed_root < own_root ? 'b' : '#';
			source.get_degree_roman(chord, buffer + 1, buffer_size - 1);
			return buffer;
		}

		if (get_interval_above_degree(chord.degree, 2) < 0) {
			snprintf(buffer, buffer_size, "? ");
			return buffer;
		}

		static const char *const major_romans[PITCHES_PER_SCALE] = { "I", "II", "III", "IV", "V", "VI", "VII" };
		static const char *const minor_romans[PITCHES_PER_SCALE] = { "i", "ii", "iii", "iv", "v", "vi", "vii" };
		const bool is_diminished = this->is_chord_diminished(chord.degree);
		const char *roman = this->is_chord_major(chord.degree)
			? major_romans[chord.degree - 1]
			: minor_romans[chord.degree - 1];

		snprintf(buffer, buffer_size, "%s%c", roman, is_diminished ? '\xF7' : ' ');
		return buffer;
	}
	// Returns a static buffer: not safe to call from two cores at once.
	const char *get_degree_roman(chord_identity_t chord) {
		static char result[DEGREE_ROMAN_LENGTH];
		return get_degree_roman(chord, result, sizeof(result));
	}

};

// ── Sets of allowed notes ───────────────────────────────────────────────
// Which of the 12 pitch classes are allowed, in any octave: bit 0 is C.
struct pitch_set_t {
	uint16_t bits = 0;

	bool contains(int pitch) const {
		return pitch >= 0 && ((bits >> (pitch % 12)) & 1);
	}
	bool empty() const {
		return bits == 0;
	}
	void add(int pitch) {
		bits |= 1u << (pitch % 12);
	}
	static pitch_set_t all() {
		pitch_set_t set;
		set.bits = 0x0FFF;
		return set;
	}
};

enum class snap_t : uint8_t {
	UP,
	DOWN,
	NEAREST     // up, when it's equally far both ways
};

// Move a pitch to an allowed note, at most max_distance semitones away. If there's nothing that way
// (the ends of the MIDI range, or too far) it tries the other way; NOTE_OFF when neither will do.
int8_t snap_pitch(
	int8_t pitch,
	pitch_set_t allowed,
	snap_t how = snap_t::UP,
	int max_distance = 127
);

// ── Chords as notes ─────────────────────────────────────────────────────
// A chord's MIDI notes, lowest first, without repeats. Positions past the end hold NOTE_OFF.
struct chord_notes_t {
	int8_t count = 0;
	int8_t notes[PITCHES_PER_CHORD] = { NOTE_OFF, NOTE_OFF, NOTE_OFF, NOTE_OFF };

	const int8_t *begin() const { return notes; }
	const int8_t *end() const { return notes + count; }
	bool empty() const { return count == 0; }
	bool contains(int8_t note) const {
		for (int8_t n : *this)
			if (n == note)
				return true;
		return false;
	}
	int8_t bass() const { return notes[0]; }
	int8_t topline() const {
		if (count == 0)
			return NOTE_OFF;
		return notes[count - 1];
	}
};

// A key and a chord in it. These are the real values: "global" is resolved before you get here, by
// harmony_setting_t::resolve(), get_global_harmony() or Conductor::get_harmony().
struct harmony_t {
	scale_identity_t scale;
	chord_identity_t chord;

	bool has_key() const {
		return scale.root_note >= 0 && scale.scale_number >= 0 && scale.scale_number < NUMBER_SCALE_INDEXES;
	}
	bool has_chord() const;

	// Every note, when there is no key.
	pitch_set_t scale_tones() const;
	// Empty when there is no chord.
	pitch_set_t chord_tones() const;

	// The scale that degrees and chords are built from: the key's, or the one that the chord is borrowed from.
	scale_index_t get_chord_source_scale() const {
		if (!chord.is_valid_chord())
			return scale.scale_number;
		return chord.get_source_scale(scale.scale_number);
	}
	// Its seven notes. The same as scale_tones(), except for borrowed chords, and in scales that don't have
	// seven notes.
	pitch_set_t chord_scale_tones() const;

	// The scale degree (1-7) that a pitch is, or 0 if it isn't one of chord_scale_tones().
	int degree_of(int pitch) const;
	// A scale degree's pitch, or NOTE_OFF. Degrees are counted up from the key's root, so in A minor the
	// third degree of octave 4 is the C of octave 5.
	int8_t degree_pitch(int degree, int octave = 0) const;

	// The scale's own notes, counted from 1 at the key's root. In a mode these are the same as the degrees,
	// unless the chord is borrowed;
	// a pentatonic has 5. NOTE_OFF when there's no such note.
	int scale_note_count() const;
	int8_t scale_note(int number, int octave = 0) const;

	// Semitones from a degree up to the note that many scale steps above it. Needs a key.
	int get_interval_above_degree(int degree, int steps) const;

	// The current chord, with its root where degree_pitch() puts it.
	chord_notes_t chord_notes(int octave = 0) const;
	// A chord built on a pitch. Empty if the pitch isn't one of chord_scale_tones().
	chord_notes_t chord_on(int8_t pitch, CHORD::Type type, int8_t inversion = 0) const;
};

// A key and chord where any part can be "global" (-1): what an output, a menu or a save file holds.
struct harmony_setting_t {
	scale_identity_t scale = { SCALE_GLOBAL, SCALE_GLOBAL_ROOT };
	chord_identity_t chord = { CHORD::GLOBAL, -1, CHORD_GLOBAL_INVERSION };

	// Fill in the global parts. With no scale type anywhere it's major; with no chord type, a triad.
	harmony_t resolve(const harmony_t &global) const;
};

// ── Quantiser ───────────────────────────────────────────────────────────
// How one output, connection or CV channel quantises. Holds no note state, so share it freely.
struct quantiser_t {
	quantise_mode_t mode = QUANTISE_MODE_NONE;
	int8_t chord_range = 3;             // furthest a note moves to reach the chord, in semitones
	bool drop_out_of_range = true;      // notes further away than that: true gives NOTE_OFF, false keeps the note

	// The mode that will be used: chord mode uses the scale while there's no chord.
	quantise_mode_t get_effective_mode(const harmony_t &harmony) const {
		if (mode == QUANTISE_MODE_CHORD && !harmony.has_chord())
			return QUANTISE_MODE_SCALE;
		return mode;
	}
	pitch_set_t get_allowed_tones(const harmony_t &harmony) const;
	int8_t apply(int8_t pitch, const harmony_t &harmony) const;
};
