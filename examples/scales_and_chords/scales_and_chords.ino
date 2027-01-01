// midihelpers: quantise notes to a scale, then play a chord progression with inversions.
//
// Prints everything on Serial, so it needs no MIDI hardware. Swap the lambdas for your MIDI
// library's sendNoteOn/sendNoteOff to play the chords for real.
//
// Build flag: -DENABLE_SCALES
// Libraries: foundling, midihelpers, Functional-Vlpp (doctea fork), LinkedList.

#include <Arduino.h>
#include "midi_helpers.h"
#include "scales.h"
#include "chord_player.h"

ChordPlayer player(
    [](int8_t channel, int8_t note, int8_t velocity) {
        Serial.printf("  note on  %-4s (%d)\n", get_note_name_c(note), note);
    },
    [](int8_t channel, int8_t note, int8_t velocity) {},
    [](int8_t channel, int8_t note, int8_t velocity) {     // bass: the lowest note of each chord
        Serial.printf("  bass     %-4s\n", get_note_name_c(note));
    }
);

void setup() {
    Serial.begin(115200);

    // 1. Quantising: snap a chromatic run to D Dorian (D E F G A B C). Notes outside the scale
    //    move up to the next scale tone. Scale 1 is Dorian (0 = major; see scales[] for all 35).
    Serial.println("MIDI 60-71 quantised to D Dorian (midihelpers names MIDI 60 \"C5\"):");
    harmony_t d_dorian;
    d_dorian.scale.scale_number = 1;
    d_dorian.scale.root_note = SCALE_ROOT_D;
    for (int8_t note = 60; note < 72; note++) {
        const int8_t q = snap_pitch(note, d_dorian.scale_tones());
        Serial.printf("  %-4s -> %s\n", get_note_name_c(note), get_note_name_c(q));
    }

    // 2. Chords built from the scale: I, IV and V7 in C major, each in a different inversion.
    player.set_scale_root(SCALE_ROOT_C);
    player.set_scale(SCALE_MAJOR);

    struct { const char *label; int8_t root; CHORD::Type type; int8_t inversion; } progression[] = {
        { "I (root position)",  60, CHORD::TRIAD,   0 },
        { "IV (1st inversion)", 65, CHORD::TRIAD,   1 },
        { "V7 (2nd inversion)", 67, CHORD::SEVENTH, 2 },
    };
    for (auto &step : progression) {
        Serial.printf("%s:\n", step.label);
        player.play_chord(step.root, step.type, step.inversion);
        player.stop_chord();
    }
}

void loop() {}
