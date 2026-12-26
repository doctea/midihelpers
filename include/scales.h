#pragma once

#ifdef ENABLE_SCALES

#if (defined __GNUC__) && (__GNUC__ >= 5) && (__GNUC_MINOR__ >= 3) && (__GNUC_PATCHLEVEL__ >= 1)
    #pragma GCC diagnostic ignored "-Wpragmas"
    #pragma GCC diagnostic ignored "-Wformat-truncation"
    #pragma GCC diagnostic ignored "-Wstringop-truncation"
#endif


#ifdef ARDUINO
  #include <Arduino.h>
#else
  #include <cinttypes>
    #include <cstdio>
#endif

#include "midi_helpers.h"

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

#define SCALE_GLOBAL_ROOT (-1)

#define MAX_INVERSIONS     4

#define MAXIMUM_OCTAVE     9

struct scale_pattern_t {
    const char *label;
    const char *interval_pattern;
    int8_t steps[PITCHES_PER_SCALE];
};

struct scale_t {
    public:

    const char *label;
    const scale_pattern_t *pattern = nullptr;
    const int rotation = 0;

    int8_t valid_chromatic_pitches[PITCHES_PER_SCALE];
};


//scale_t *make_scale_t_from_string(const char *scale_signature, const char *name, int rotation = 0);
scale_pattern_t *make_scale_pattern_t_from_string(const char *scale_pattern, const char *name);
scale_t *make_scale_t_from_pattern(const scale_pattern_t *scale_signature, const char *name, int rotation = 0);

extern const scale_pattern_t *scale_patterns[];
extern const scale_t *scales[];
extern const size_t NUMBER_SCALES;
//#define NUMBER_SCALES ((sizeof(scales)/sizeof(scale_t)))    // uses size of real scales[] array, ie existant scales, rather than the SCALE enum (which has an extra value to represent GLOBAL)
    
/*enum SCALE {
    MAJOR,
    MINOR_NATURAL,
    MINOR_MELODIC,
    MINOR_HARMONIC,
    MINOR_HUNGARIAN,
    LYDIAN,
    MIXOLYDIAN,
    PHRYGIAN,
    WHOLE_TONE,
    //test,
    GLOBAL
};*/
typedef int8_t scale_index_t;
#define SCALE_MAJOR 0
#define SCALE_FIRST SCALE_MAJOR
#define SCALE_GLOBAL (-1)

// Scale types ordered so each step moves exactly one non-root note by a semitone (non-wrapping).
extern const scale_index_t scale_smooth_order[];
extern const size_t NUMBER_SCALE_SMOOTH_ORDER;

// Scale type to show at a menu position; smooth order when SCALE_SELECTOR_SMOOTH_ORDER is defined.
scale_index_t get_scale_for_selector_position(size_t position);

// Cycle through every root x scale combination, each step moving one note by a semitone.
#define HARMONY_WALK_LENGTH 420

bool harmony_walk_get(int index, int8_t &root, scale_index_t &scale);
// Returns -1 if the combination isn't on the walk.
int harmony_walk_find_index(int8_t root, scale_index_t scale);
const char *harmony_walk_get_label(int index);

#define PITCHES_PER_CHORD 4
#define MAXIMUM_INVERSIONS  PITCHES_PER_CHORD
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


#ifdef ENABLE_SCREEN
    #include "menu.h"
    extern labelled_value_list_t<int8_t> degree_value_label_list;
#endif


// Quantisation mode for note outputs and displays
// NONE: no quantisation, SCALE: quantise to scale, CHORD: quantise to chord
typedef enum quantise_mode_t : int8_t {
    QUANTISE_MODE_NONE = 0,
    QUANTISE_MODE_SCALE = 1,
    QUANTISE_MODE_CHORD = 2
} quantise_mode_t;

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
    // enum Type : int {
    //     GLOBAL = -1,
    //     TRIAD = 0,
    //     SUS2 = 1,
    //     SUS4 = 2,
    //     SEVENTH = 3,
    //     NINTH = 4,
    //     OCTAVE_1 = 5,
    //     OCTAVE_2 = 6,
    //     OCTAVE_3 = 7,
    //     NONE = 8,
    // };
};

#define NUMBER_CHORDS (sizeof(chords)/sizeof(chord_t))


class chord_identity_t {
    public:
    CHORD::Type type = CHORD::TRIAD;
    int8_t degree = -1;     // 1-based 
    int8_t inversion = 0;
    //int8_t velocity = MIDI_MAX_VELOCITY;

    bool diff(chord_identity_t other) const {
        if (
            this->type!=other.type ||
            this->degree!=other.degree ||
            this->inversion!=other.inversion
        ) return true;

        return false;
    }
    bool is_valid_chord() const {
        return this->degree>0;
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
#define DEGREE_ROMAN_LENGTH 5
#define CHORD_NAME_LENGTH   16
#define PITCH_STRING_LENGTH 40

class scale_identity_t {
    public:

    scale_index_t scale_number = 0;
    int_fast8_t root_note = SCALE_ROOT_C;

    private:
    int get_interval_above_degree(int degree, int scale_steps) const {
        if (degree < 1 || degree > PITCHES_PER_SCALE ||
            scale_number < 0 || static_cast<size_t>(scale_number) >= NUMBER_SCALES ||
            scales[scale_number] == nullptr) {
            return -1;
        }

        const int root_degree = degree - 1;
        const int target_degree = root_degree + scale_steps;
        const scale_t &scale = *scales[scale_number];
        return scale.valid_chromatic_pitches[target_degree % PITCHES_PER_SCALE]
            + 12 * (target_degree / PITCHES_PER_SCALE)
            - scale.valid_chromatic_pitches[root_degree];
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
    const char *get_degree_roman(chord_identity_t chord, char *buffer, size_t buffer_size) {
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


class chord_instance_t {
    public:
    //SCALE scale = SCALE::MAJOR;
    scale_identity_t scale;
    chord_identity_t chord;
    //CHORD::Type type = CHORD::NONE;
    int8_t chord_root = NOTE_OFF;
    //int8_t inversion = 0;
    int8_t velocity = MIDI_MAX_VELOCITY;
    bool changed = true;
    int8_t pitches[PITCHES_PER_CHORD] = { NOTE_OFF, NOTE_OFF, NOTE_OFF, NOTE_OFF };

    int8_t get_num_notes() {
        return sizeof(pitches)/sizeof(int8_t);
    }

    const char *get_label() {
        if (chord.type < 0 || chord.type >= CHORD::NONE)    // e.g. after clear(), which sets NONE
            return "---";
        return chords[chord.type].label;
    }
    // Writes to the caller's buffer and leaves this object alone, so one core can
    // describe a chord that the other core is playing. Returns the buffer.
    const char *get_pitch_string(char *buffer, size_t buffer_size) const {
        // read the type once, in case the other core clears the chord part-way through
        const CHORD::Type type = chord.type;
        const char *type_label = "N/A";
        if (type != CHORD::NONE)
            type_label = chords[type].label;

        char root_name[NOTE_NAME_LENGTH];
        char pitch_names[PITCHES_PER_CHORD][NOTE_NAME_LENGTH];
        format_note_name(root_name, sizeof(root_name), chord_root);
        for (int i = 0 ; i < PITCHES_PER_CHORD ; i++)
            format_note_name(pitch_names[i], sizeof(pitch_names[i]), pitches[i]);

        snprintf(
            buffer, 
            buffer_size, 
            "%3s %6s: %3s,%3s,%3s,%3s inv%1i,ve=%3i", 
            root_name, 
            type_label, 
            pitch_names[0], 
            pitch_names[1], 
            pitch_names[2], 
            pitch_names[3], 
            chord.inversion,
            velocity
        );
        return buffer;
    }
    char pitch_string[PITCH_STRING_LENGTH];
    // Caches the text in this object: only call it from the core that owns the chord.
    const char *get_pitch_string() {
        if (changed) {
            get_pitch_string(pitch_string, sizeof(pitch_string));
            changed = false;
        }
        return pitch_string;
    }
    void set(CHORD::Type type, int8_t root, int8_t inversion = 0, int8_t velocity = 0) {
        //this->clear();
        this->chord.type = type;
        this->chord_root = root;
        this->chord.inversion = inversion;
        this->velocity = velocity;
        this->changed = true;
    }
    void set_from_chord_identity(chord_identity_t chord_identity, int8_t root, scale_index_t scale) {
        this->chord.type = chord_identity.type;
        //this->chord_root = root;
        this->chord_root = root + scales[scale]->valid_chromatic_pitches[chord_identity.degree-1];
        this->chord.inversion = chord_identity.inversion;
        this->scale.scale_number = scale;
        this->changed = true;
    }
    void set_chord_type(CHORD::Type type) {
        this->chord.type = type;
        this->changed = true;
    }
    void set_chord_root(int8_t root) {
        this->chord_root = root;
        this->changed = true;
    }
    void set_pitch(int note_number, int8_t pitch) {
        pitches[note_number] = pitch;
        this->changed = true;
    }
    void set_inversion(int8_t inversion) {
        this->chord.inversion = inversion;
        this->changed = true;
    }
    void set_velocity(int8_t velocity) {
        this->velocity = velocity;
        this->changed = true;
    }
    void clear() {
        this->chord.type = CHORD::NONE;
        this->chord_root = -1;
        this->chord.inversion = 0;
        this->velocity = 0;
        memset(pitches, -1, sizeof(pitches));
        this->changed = true;
    }
    bool diff(chord_instance_t *other) {
        if (
            this->chord.type!=other->chord.type ||
            this->chord_root!=other->chord_root ||
            this->chord.inversion!=other->chord.inversion ||
            this->velocity!=other->velocity ||
            memcmp(this->pitches, other->pitches, sizeof(this->pitches))!=0
        ) return true;

        return false;
    }
    /*void copy_from(chord_instance_t source) {
        memcpy(this, source, sizeof(chord_instance_t));
    }*/
};

// Gives "---" when there is no valid chord.
// Returns a static buffer: not safe to call from two cores at once.
const char *get_chord_name(scale_identity_t scale, chord_identity_t chord);
// Writes to the caller's buffer, so it is safe from any core. Returns the buffer.
const char *get_chord_name(scale_identity_t scale, chord_identity_t chord, char *buffer, size_t buffer_size);

/*SCALE& operator++(SCALE& orig);
SCALE operator++(SCALE& orig, int);
SCALE& operator--(SCALE& orig);
SCALE operator--(SCALE& orig, int);*/

// todo: make use of this to replace the scale and chord variables
struct quantise_settings_t {
    int8_t scale_root = SCALE_ROOT_C;
    scale_index_t scale_type = SCALE_FIRST;
    chord_identity_t chord_identity = {CHORD::TRIAD, -1, 0};
};

void set_global_scale_identity_target(scale_identity_t *scale);
void set_global_chord_identity_target(chord_identity_t *chord_identity);

int8_t get_effective_scale_root(int8_t scale_root);
scale_index_t get_effective_scale_type(scale_index_t scale_number);

int8_t get_global_scale_root();
scale_index_t get_global_scale_type();
scale_identity_t *get_global_scale_identity();
int8_t get_global_chord_degree();


chord_identity_t get_global_chord_identity();
int8_t get_effective_chord_degree(int8_t chord_degree);
CHORD::Type get_effective_chord_type(CHORD::Type chord_type);
int8_t get_effective_chord_inversion(int8_t inversion);

// Snap upward, using the nearest lower tone at the MIDI ceiling.
// An unresolved global root passes valid notes through.
int8_t quantise_pitch_to_scale(int8_t pitch, int8_t root_note = SCALE_GLOBAL_ROOT, scale_index_t scale_number = SCALE_GLOBAL, bool debug = false); //, chord_identity_t chord_identity = {CHORD::TRIAD, -1, 0});
// Search neighbouring octaves within tolerance; zero requires chord membership.
// An unresolved global root passes valid notes through.
int8_t quantise_pitch_to_chord(int8_t pitch, int8_t quantise_to_nearest_range = 0, int8_t scale_root = SCALE_GLOBAL_ROOT, scale_index_t scale_number = SCALE_GLOBAL, chord_identity_t chord_identity = {CHORD::GLOBAL, -1, 0}, bool debug = false);
// Get the Nth note (zero-based) of a chord, or -1 if there isn't one.
// Inversion N raises the lowest N chord tones by an octave. With reorder_notes, notes come back
// in ascending order, so note 0 is the bass; without it, they stay in chord-spelling order.
int8_t get_quantise_pitch_chord_note(int8_t pitch, CHORD::Type chord_number, int8_t note_of_chord, int8_t root_note = SCALE_GLOBAL_ROOT, scale_index_t scale_number = SCALE_GLOBAL, int inversion = 0, bool reorder_notes = true,bool debug = false);

// Gets the pitch for a scale degree; invalid degrees or unresolved roots return NOTE_OFF.
int8_t quantise_get_root_pitch_for_degree(int8_t degree, int8_t root_note = SCALE_GLOBAL_ROOT, scale_index_t scale_number = SCALE_GLOBAL);


void print_scale(int8_t root_note, scale_index_t scale_number); //, bool debug = false);
void print_scale(int8_t root_note, scale_t scale);

void dump_all_scales_and_chords(bool all_inversions = false, bool debug = false);
void dump_all_chords(bool all_inversions = false, bool debug = false);
void dump_all_scales();

#endif