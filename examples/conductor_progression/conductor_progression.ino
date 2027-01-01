// midihelpers: drive the Conductor's chord yourself, a chord a bar, without the Arranger.
//
// The Conductor holds the harmony (key, scale and current chord) that everything else follows:
// seqlib's chord, bass and arp outputs, and anything that quantises with the global chord. The
// Arranger is the full-featured way to sequence chords (sections, a playlist, menus); for a fixed
// progression, or chords that come from somewhere else (a MIDI keyboard, a CV input, your own
// sequencer), setting the Conductor's chord directly on each bar is enough. This is how Kipple's
// 06 example worked before it switched to the Arranger.
//
// Prints everything on Serial, so it needs no MIDI hardware.
//
// Build flags: -DENABLE_SCALES (and -DENABLE_PARAMETERS if you want the harmony parameters)
// Libraries: foundling, midihelpers, Functional-Vlpp (doctea fork), LinkedList.

#include <Arduino.h>
#include "midi_helpers.h"
#include "scales.h"
#include "conductor.h"

// One chord a bar: scale degree and inversion (I - V - vi - IV, voiced close together).
const int8_t PROGRESSION[4][2] = { {1, 2}, {5, 2}, {6, 1}, {4, 1} };

// Call this at the start of every bar, for example when is_bpm_on_bar(ticks) is true.
void play_chord_for_bar(int bar) {
    chord_identity_t chord;
    chord.type = CHORD::TRIAD;
    chord.degree = PROGRESSION[bar % 4][0];
    chord.inversion = PROGRESSION[bar % 4][1];
    conductor->set_chord_identity(chord);   // anything following the Conductor hears this
}

void setup() {
    Serial.begin(115200);

    conductor = new Conductor();
    conductor->set_scale_identity(SCALE_ROOT_C, SCALE_MAJOR);

    // Something that follows the harmony: here, just report each change. seqlib's
    // setup_output() registers its outputs the same way.
    conductor->register_harmony_change_callback(
        [](const scale_identity_t &scale, const chord_identity_t &chord) {
            Serial.printf("  harmony changed: degree %d, inversion %d\n", chord.degree, chord.inversion);
        }
    );

    // A melody line that snaps to the current chord: the same quantising seqlib's outputs use
    // in chord mode. Each bar, the same four notes land on different chord tones.
    quantiser_t quantiser;
    quantiser.mode = QUANTISE_MODE_CHORD;
    quantiser.chord_range = 12;                  // nearest chord tone within an octave
    const int8_t melody[] = { 60, 62, 65, 67 };
    for (int bar = 0; bar < 8; bar++) {
        play_chord_for_bar(bar);
        Serial.printf("bar %d:", bar);
        for (int8_t note : melody) {
            const int8_t snapped = quantiser.apply(
                note,
                conductor->get_harmony()         // the key and chord the Conductor holds now
            );
            Serial.printf(" %s->%s", get_note_name_c(note), get_note_name_c(snapped));
        }
        Serial.printf("\n");
    }
}

void loop() {}
