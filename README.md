# midihelpers

Timing, harmony and MIDI building blocks for Arduino-platform music devices: clock and transport,
time signatures, keys, scales, chords and quantising, a song arranger, and a shared conductor
that keeps every track on the same tempo, key and chord.

Runs on Teensy 4.x and RP2040/RP2350, and on the desktop for tests and simulators.
Used by [Penfield](https://github.com/doctea/usb_midi_clocker), [Microlidian](https://github.com/doctea/Microlidian),
[Compulidian](https://github.com/doctea/Compulidian) and [seqlib](https://github.com/doctea/seqlib).

> **Status:** in active use in the projects above. APIs still change between versions; pin a
> version (tag) in your `platformio.ini`.

## What's in it

| Area | Headers | Enable with |
|---|---|---|
| **Clock and transport.** Internal clock (uClock or a lightweight fallback); sync from USB MIDI, DIN MIDI or CV clock; start/stop/continue; restart on the next bar | `clock.h`, `bpm.h` | `USE_UCLOCK`, `ENABLE_CLOCK_INPUT_MIDI_DIN`, `ENABLE_CLOCK_INPUT_CV` |
| **Musical position.** Ticks to step, beat, bar and phrase; `is_bpm_on_beat()`, `is_bpm_on_bar()` and friends | `bpm.h` | always |
| **Time signatures.** Bar and phrase lengths follow the time signature | `bpm.h`, `conductor.h` | `ENABLE_TIME_SIGNATURE` |
| **Tap tempo** | `taptempo.h` | `ENABLE_TAPTEMPO` |
| **Scales and keys.** 35 scales (every mode of major, melodic minor, harmonic major, harmonic minor and double harmonic), quantise to scale, scale degrees, roman numerals | `scales.h` | `ENABLE_SCALES` |
| **Chords.** Triad, sus2, sus4, 7th, 9th and octave stacks, built on any scale degree, with inversions; quantise to chord with a tolerance | `scales.h` | `ENABLE_SCALES` |
| **Harmony values.** A key and chord as one plain value: its scale tones, chord notes and degrees, and quantisers to apply to it. No Arduino code, globals or heap, so it suits small chips too | `harmony.h` | always |
| **ChordPlayer.** Plays chords to your note callbacks, with separate bass and top-line outputs, and can keep shared notes held across chord changes | `chord_player.h` | `ENABLE_SCALES` |
| **Conductor.** One shared BPM, time signature, key, scale and current chord, with change callbacks, menu pages, save/load and modulatable chord type, degree and inversion | `conductor.h` | `ENABLE_SCALES`; `ENABLE_PARAMETERS` for modulation |
| **Harmony walk.** A 420-step path through every root and scale, one semitone change per step, as a modulatable parameter | `harmony_walk_parameter.h` | `ENABLE_SCALES` + [parameters](https://github.com/doctea/parameters) |
| **Arranger.** Song sections with a chord per bar, a playlist with repeats, chord changes per bar or phrase, looping, quantised jumps | `arranger.h` | `ENABLE_ARRANGER` |
| **CV pitch + trigger input.** Turns a 1V/oct input and a gate into quantised notes | `pitch_trigger_source.h`, `cv_pitch_trigger_core.h` | + parameters |
| **Note tracking.** Held notes with reference counts and transposition | `notetracker.h` | always |
| **Names and drums.** Note names, GM drum note numbers and names, MIDIMUSO CV12 mappings | `midi_helpers.h`, `Drums.h` | always |
| **USB MIDI on RP2040/RP2350** via TinyUSB | `midi_usb/*` | `USE_TINYUSB` |
| **Menu widgets** for all of the above | `mymenu/*` | `ENABLE_SCREEN` + [mymenu](https://github.com/doctea/mymenu) |
| **Profiling.** Timing histograms for finding slow code | `profiling.h` | `ENABLE_PROFILING` |

## Quick example

From [`examples/scales_and_chords`](examples/scales_and_chords), which prints everything on Serial:

```cpp
#include "scales.h"
#include "chord_player.h"

ChordPlayer player(
    [](int8_t channel, int8_t note, int8_t velocity) { /* send note on */ },
    [](int8_t channel, int8_t note, int8_t velocity) { /* send note off */ },
    [](int8_t channel, int8_t note, int8_t velocity) { /* bass note on */ }
);

void setup() {
    harmony_t d_dorian;
    d_dorian.scale.scale_number = 1;
    d_dorian.scale.root_note = SCALE_ROOT_D;
    int8_t note = snap_pitch(61, d_dorian.scale_tones());         // C# -> D

    player.set_scale_root(SCALE_ROOT_C);
    player.set_scale(SCALE_MAJOR);
    player.play_chord(65, CHORD::TRIAD, 1);                       // F major, 1st inversion: A C F
    player.stop_chord();
}
```

Build with `-DENABLE_SCALES`. The example has been built and run on the desktop (against the
Penfield desktop-sim shim) but not yet on hardware.

More examples:

- [`examples/conductor_progression`](examples/conductor_progression): set the Conductor's chord
  yourself, a chord a bar, without the Arranger, and quantise a melody to it. Handy for a fixed
  progression, or chords that come from a keyboard or another sequencer.

## Installing

```ini
lib_deps =
    https://github.com/doctea/foundling
    https://github.com/doctea/midihelpers
    https://github.com/doctea/Functional-Vlpp      ; doctea's fork
    vortigont/LinkedList
    ; with USE_UCLOCK: the projects above build against doctea's uClock fork
    uClock=https://github.com/doctea/uClock#fix/external-sync
```

Depending on which features you enable, you also need [saveloadlib](https://github.com/doctea/saveloadlib)
(`ENABLE_STORAGE`), [mymenu](https://github.com/doctea/mymenu) (`ENABLE_SCREEN`) and
[parameters](https://github.com/doctea/parameters) (`ENABLE_PARAMETERS`, the harmony walk parameter,
CV pitch input).

## Build flags

| Flag | Effect |
|---|---|
| `ENABLE_SCALES` | Scales, chords, quantising, ChordPlayer, Conductor harmony |
| `ENABLE_TIME_SIGNATURE` | Time signatures other than 4/4 |
| `ENABLE_ARRANGER` | Song sections and playlists |
| `ENABLE_TAPTEMPO` | Tap tempo |
| `ENABLE_PARAMETERS` | Modulatable chord type, degree and inversion on the Conductor |
| `ENABLE_STORAGE` | Save/load via saveloadlib |
| `ENABLE_SCREEN` | mymenu widgets |
| `ENABLE_PROFILING` | Timing histograms |
| `USE_UCLOCK` | uClock for the internal clock (recommended) |
| `ENABLE_CLOCK_INPUT_MIDI_DIN`, `ENABLE_CLOCK_INPUT_CV` | More external clock sources |
| `USE_TINYUSB`, `USE_DINMIDI` | USB and DIN MIDI on RP2040/RP2350 (see below) |
| `SCALE_SELECTOR_SMOOTH_ORDER` | Scale menus step through scales one semitone change at a time |
| `NUM_SONG_SECTIONS`, `CHORDS_PER_SECTION`, `NUM_PLAYLIST_SLOTS`, `MAX_REPEATS` | Arranger sizes |

## Quantisation

Scale quantisation snaps upward to the next scale tone, including across an octave boundary. At the MIDI ceiling (127), it uses the nearest lower scale tone instead of dropping the note.

Chord quantisation searches both neighbouring octaves for the nearest chord tone within the requested tolerance. A tolerance of zero only accepts notes already in the chord; a note can still be dropped when no chord tone is close enough.

Chord inversion N raises the lowest N chord tones by an octave. Notes are returned lowest first, so note 0 is the bass: C major is C E G, then E G C, then G C E.

When two chord tones are equally near, the note moves up, whatever the inversion.

Without a configured global root, inherited quantisation passes notes through. An explicit root with no global scale type uses the major scale.

### Using it

Get the harmony once and ask it. `harmony.h` has no globals, no Arduino and no menus in it, so it can be used on its own:

```cpp
const harmony_t harmony = conductor->get_harmony();     // or { { SCALE_MAJOR, SCALE_ROOT_C }, { CHORD::TRIAD, 1, 0 } }

for (int8_t note : harmony.chord_notes(4)) { /* every note of the chord, lowest first */ }
bool in_key = harmony.scale_tones().contains(61);
int8_t snapped = snap_pitch(61, harmony.chord_tones(), snap_t::NEAREST, 3);

quantiser_t quantiser;                                  // one per output or CV channel
quantiser.mode = QUANTISE_MODE_CHORD;
int8_t note = quantiser.apply(61, harmony);
```

- A `harmony_t` never holds "global" markers. `harmony_setting_t` does: it's what an output or menu keeps, and `resolve()` fills in the global parts.
- A quantiser in chord mode uses the scale while no chord is set.
- `ChordPlayer::set_play_mode()` chooses what `trigger_on_for_pitch()` plays: the note as it is, the nearest note in the scale, or a chord.
- `ChordPlayer::play()` takes the notes from `chord_notes()` or `chord_on()`.

### Scales without seven notes

Scales 35 to 40 are chromatic, major pentatonic, minor pentatonic, blues, whole tone and diminished (half-whole). Notes are quantised to the scale's own notes. Chords need a seven-note scale, so they come from a related one: major for chromatic and major pentatonic, natural minor for minor pentatonic and blues, lydian dominant for whole tone, and mixolydian flat 2 for diminished. So a chord can hold notes that the scale doesn't.

- `scale_tones()`, `scale_note()` and `scale_note_count()` are the scale's own notes.
- `chord_scale_tones()`, `degree_pitch()` and `chord_notes()` use the seven-note scale.

These scales aren't on the harmony walk.

### Borrowed chords

A chord can come from another scale on the key's root. Set its `borrowed_scale`: in C major, degree 4 borrowed from Aeolian is F minor, and degree 6 is A flat. The key doesn't change, so `scale_tones()` and scale quantising stay in C major while `chord_notes()` and chord quantising follow the borrowed chord.

The Arranger saves it per chord. In its chord rows, press select past the inversion to choose the scale; a `'` after the degree marks a borrowed chord.

### Moving from the older functions

These have been removed. In each, `harmony` is `conductor->get_harmony()`, `get_global_harmony()`, or a key and chord of your own; settings that can be "global" go in a `harmony_setting_t`, and `resolve()` fills them in.

| Before | Now |
|---|---|
| `quantise_pitch_to_scale(pitch)` | `snap_pitch(pitch, harmony.scale_tones())` |
| `quantise_pitch_to_chord(pitch, range)` | `quantiser.apply(pitch, harmony)`, with `mode` and `chord_range` set |
| `get_quantise_pitch_chord_note(...)` for each note | `harmony.chord_notes(octave)`, or `harmony.chord_on(pitch, type, inversion)` |
| `quantise_get_root_pitch_for_degree(degree)` | `harmony.degree_pitch(degree)` |
| `get_effective_...()`, `get_global_scale_root()`, `get_global_scale_type()`, `get_global_chord_identity()`, `get_global_chord_degree()` | `harmony_setting_t::resolve()`, `get_global_harmony()` |
| `ChordPlayer::set_quantise()`, `set_play_chords()` | `set_play_mode()` with `NOTES`, `SCALE_NOTES` or `CHORDS` |
| `Conductor::quantise_to_scale()`, `quantise_to_chord()` | `conductor->get_quantiser()`, or the functions above |
| `NoteTracker::held_note_on()`, `held_note_off()` | `press()`, `release()`, which return the note to stop |
| `NoteTracker::is_note_held_transposed()` | `is_sounding()` |

## Chord modulation

With `ENABLE_PARAMETERS`, the conductor has "Chord Type", "Chord Degree" and "Chord Inversion" parameters. Modulating them changes the chord in effect but not the global chord itself, so modulation is never saved into it, and each new chord arrives already modulated.

- **Chord Type** shows and sets the current chord's type. Modulation moves it up or down the list from there, staying within the range.
- **Chord Degree** and **Chord Inversion** are offsets from the current chord, with 0 in the middle. Degrees wrap around the scale; inversions stop at the lowest and highest. Set by hand, they apply to every chord.

## Harmony walk

The Conductor Harmony page includes a Harmony walk control that cycles through all 420 root and scale combinations. Each adjacent step, including the wraparound, moves one note by one semitone. Root and scale change together.

Define `SCALE_SELECTOR_SMOOTH_ORDER` to order the ordinary scale selector so adjacent modes differ by one semitone while keeping the root fixed. This is off by default and does not change scale IDs.

Penfield exposes Conductor's Harmony walk, root note, and mode as modulatable parameters in the Harmony page's low-memory parameter controls. Each parameter follows external edits to its value; mode uses the active scale-selector ordering. With storage enabled, modulation slots and ranges are scene settings, while the Conductor's root, mode, and chord remain project settings. Per-scene harmony itself is not implemented.

## Setting up MIDI and USB MIDI on RP2040 boards

### USB MIDI device

- add -DUSE_TINYUSB
- define -DUSB_MIDI_VID=0x1337 vendor ID
- define -DUSB_MIDI_PID=0xBEEF product ID
- define -DUSB_MIDI_MANUFACTURER="\"TyrellCorp\"" manufacturer string
- define -DUSB_MIDI_PRODUCT="\"FunkyDevice\"" product string

### Serial/DIN MIDI output

- define -DUSE_DINMIDI
- define -DMIDI_SERIAL_SPIO
- define -DMIDI_SERIAL_OUT_PIN=D6 or whatever pin you're using for output

## Tests

Tests live in `test/native/` and run on the host (no hardware needed) via PlatformIO's native environment.

### Running tests

```bash
# From the midihelpers/ directory:
pio test -e native

# Or use the helper script (works from any directory):
bash scripts/run_tests.sh

# Verbose output (shows individual PASS/FAIL lines):
pio test -e native -vv
```

The test binary is built, run, and results printed automatically.  
PlatformIO compiles the files in `test/native/`; test functions must also be registered with `RUN_TEST` in the entry point.

The same command runs the real-code quantisation regressions: 53,760 scale cases and 48,168,960 chord cases, plus focused checks for octave boundaries, MIDI limits, invalid notes, inversion spelling, debug output and global inheritance. The independent references check scale membership and the nearest valid MIDI chord tone.

These are host checks, not proof of hardware behaviour. The native build also needs the sibling `saveloadlib` and `foundling` libraries.

### Test infrastructure

| Path | Purpose |
|---|---|
| `platformio.ini` | Defines the `native` env and builds the real quantisation sources |
| `test/native/arranger_test_stubs.cpp` | Global variable definitions needed by saveloadlib and bpm.h |
| `test/native/test_quantisation.cpp` | Registers the shared standalone quantisation regressions |
| `test/native/test_harmony.cpp` | Checks `harmony.h`: the scale tables, chords as notes, snapping, global settings and quantisers |
| `test/native/test_chord_player.cpp` | Plays inverted chords through the real `ChordPlayer` and checks its note, bass and topline callbacks |
| `test/native/test_conductor_chord.cpp` | Checks the conductor's global chord, its degree and inversion offsets, and that only the base chord is saved |
| `test/test_chord_quantise.cpp` | Scale/chord regression cases and independent reference calculations |
| `test/native/stubs/native_prelude.h` | Supplies Arduino types and Foundling debug wrappers to C++ sources, without affecting Unity's C files |
| `test/native/stubs/Arduino.h` | Arduino types (`String`, `SerialStub`, `F()`, `constrain()`) |
| `test/native/stubs/bpm.h` | Forwarder → real `include/bpm.h` (already native-compatible) |
| `test/native/stubs/LinkedList.h` | std::vector-backed LinkedList stub |
| `test/native/stubs/functional-vlpp.h` | std::function-backed vl::Func stub |
| `test/native/stubs/scales.h` | Unused (real scales.h guards Arduino includes itself) |

### Writing a new test

1. Add a `void test_my_feature()` function in `test/native/test_arranger.cpp`  
   (or create a new `test/native/test_foo.cpp` for a different class).

2. Use Unity assertion macros:
   ```cpp
   TEST_ASSERT_EQUAL_INT(expected, actual);
   TEST_ASSERT_EQUAL_UINT8(expected, actual);
   TEST_ASSERT_TRUE(expr);
   TEST_ASSERT_FALSE(expr);
   TEST_ASSERT_NULL(ptr);
   TEST_ASSERT_NOT_NULL(ptr);
   ```

3. Register it in `main()`:
   ```cpp
   RUN_TEST(test_my_feature);
   ```

4. Use the `tick_bars(Arranger* a, int n)` helper to advance time:
   ```cpp
   void test_my_feature() {
       Arranger a;
       a.setup_saveable_settings();
       // configure a.song_sections / a.playlist as needed
       a.on_restart();          // sets playlist_position=0, applies section 0
       tick_bars(&a, 4);        // advance 4 bars (calls on_bar() 4 times)
       TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
   }
   ```

5. `setUp()` (called before every test) resets `ticks`, `ts_phase_offset`, and  
   `current_time_signature` to defaults automatically — no manual cleanup needed.

### Build flags (from platformio.ini)

```
-DENABLE_STORAGE -DENABLE_ARRANGER -DENABLE_TIME_SIGNATURE -DENABLE_SCALES
```

Add further `-DENABLE_*` flags there if testing code guarded by other defines.

## Licence

Copyright (c) Tristan Rowley.

Licensed under the [Mozilla Public License 2.0](LICENSE). In short: you can use this library in
any project, open or closed, commercial or not. If you distribute a modified version of this
library's own files (for example in firmware for a product you sell), you must make those modified
files available under the same licence. Your own code that uses the library stays yours.
