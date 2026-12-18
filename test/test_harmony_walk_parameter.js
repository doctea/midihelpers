const fs = require('fs');
const os = require('os');
const path = require('path');
const { spawnSync } = require('child_process');

const root = path.resolve(__dirname, '..');
const parameters = path.resolve(root, '../parameters');
const stripIncludes = filename => fs.readFileSync(filename, 'utf8')
    .replace(/^\s*#(?:include .*|pragma once)\r?$/gm, '');
const parameter = stripIncludes(path.join(parameters, 'include/parameters/Parameter.h'));
const walkParameter = stripIncludes(path.join(root, 'include/harmony_walk_parameter.h'));
const source = `
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include "Arduino.h"
using byte = uint8_t;
unsigned long millis() { return 100; }
float map(float value, float inMin, float inMax, float outMin, float outMax) {
    return outMin + (value - inMin) * (outMax - outMin) / (inMax - inMin);
}
#define Serial_printf(...) ((void)0)
#define Serial_println(...) ((void)0)
#define Serial_print(...) ((void)0)
#define Serial_flush() ((void)0)
#define Debug_printf(...) ((void)0)
#define FLASHMEM
#include "ParameterTypes.h"
#include "functional-vlpp.h"
#include "conductor.h"
${parameter}
${walkParameter}

SerialStub Serial;
const char *note_names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const char *get_note_name_c(int pitch, int, bool) { return note_names[(pitch % 12 + 12) % 12]; }
static float modulation = 0;
const char *FloatParameter::get_input_name_for_slot(int8_t) { return ""; }
const char *FloatParameter::get_input_group_and_name_for_slot(int8_t) { return ""; }
void FloatParameter::set_slot_input(int8_t, const char *) {}
void FloatParameter::set_slot_input(int8_t slot, BaseParameterInput *input) { connections[slot].parameter_input = input; }
bool FloatParameter::is_modulation_slot_active(int) { return false; }
float FloatParameter::get_modulation_value() { return modulation; }
void FloatParameter::tick_sh(uint32_t) {}

static void setWalk(Conductor &conductor, int index) {
    int8_t root;
    scale_index_t scale;
    assert(harmony_walk_get(index, root, scale));
    conductor.set_scale_identity(root, scale);
}
static int selectorPosition(scale_index_t scale) {
    for (size_t position = 0; position < NUMBER_SCALES; ++position)
        if (get_scale_for_selector_position(position) == scale) return (int)position;
    return -1;
}
static int currentWalk(Conductor &conductor) {
    return harmony_walk_find_index(conductor.get_scale_root(), conductor.get_scale_type());
}
int main() {
    Conductor conductor;
    int notifications = 0;
    conductor.register_harmony_change_callback([&](const scale_identity_t &, const chord_identity_t &) { ++notifications; });
    HarmonyWalkParameter parameter(&conductor);
    ConductorRootNoteParameter root_parameter(&conductor);
    ConductorModeParameter mode_parameter(&conductor);
    ConductorChordTypeParameter chord_parameter(&conductor);
    assert(currentWalk(conductor) == 0 && parameter.getCurrentDataValue() == 0);
    assert(root_parameter.getCurrentDataValue() == 0);
    assert(mode_parameter.getCurrentDataValue() == selectorPosition(SCALE_MAJOR));
    assert(chord_parameter.getCurrentDataValue() == CHORD::TRIAD);
    setWalk(conductor, 20);
    assert(notifications == 1 && parameter.getCurrentDataValue() == 20);
    int8_t selected_root;
    scale_index_t selected_scale;
    assert(harmony_walk_get(20, selected_root, selected_scale));
    assert(root_parameter.getCurrentDataValue() == selected_root);
    assert(mode_parameter.getCurrentDataValue() == selectorPosition(selected_scale));
    modulation = 10.0f / 419.0f;
    parameter.update_mixer();
    assert(currentWalk(conductor) == 30 && parameter.getCurrentDataValue() == 20);
    setWalk(conductor, 20);
    parameter.update_mixer();
    assert(currentWalk(conductor) == 30 && parameter.getCurrentDataValue() == 20);
    conductor.set_chord_degree(2);
    assert(parameter.getCurrentDataValue() == 20);
    parameter.update_mixer();
    assert(currentWalk(conductor) == 30 && parameter.getCurrentDataValue() == 20);
    setWalk(conductor, 60);
    assert(parameter.getCurrentDataValue() == 60);
    parameter.update_mixer();
    assert(currentWalk(conductor) == 70 && parameter.getCurrentDataValue() == 60);
    modulation = 0;
    parameter.update_mixer();
    assert(currentWalk(conductor) == 60 && parameter.getCurrentDataValue() == 60);
    setWalk(conductor, 418);
    modulation = 10.0f / 419.0f;
    parameter.update_mixer();
    assert(currentWalk(conductor) == 419 && parameter.getCurrentDataValue() == 418);
    setWalk(conductor, 1);
    modulation = -10.0f / 419.0f;
    parameter.update_mixer();
    assert(currentWalk(conductor) == 0 && parameter.getCurrentDataValue() == 1);

    conductor.set_scale_root(4);
    assert(root_parameter.getCurrentDataValue() == 4);
    modulation = 1.0f / 11.0f;
    root_parameter.update_mixer();
    assert(conductor.get_scale_root() == 5 && root_parameter.getCurrentDataValue() == 4);
    modulation = 0;
    root_parameter.update_mixer();
    assert(conductor.get_scale_root() == 4);

    const scale_index_t third_mode = get_scale_for_selector_position(3);
    conductor.set_scale_type(third_mode);
    assert(mode_parameter.getCurrentDataValue() == 3);
    modulation = 1.0f / (NUMBER_SCALES - 1);
    mode_parameter.update_mixer();
    assert(conductor.get_scale_type() == get_scale_for_selector_position(4));
    assert(mode_parameter.getCurrentDataValue() == 3);
    modulation = 0;
    mode_parameter.update_mixer();
    assert(conductor.get_scale_type() == third_mode);

    // Chord Type follows the chord's type and shows its name.
    conductor.set_chord_identity({ CHORD::SUS2, 1, 0 });
    assert(chord_parameter.getCurrentDataValue() == CHORD::SUS2);
    assert(std::strcmp(chord_parameter.getFormattedValue(), "Sus 2") == 0);
    // Modulation moves the type in effect, not the chord's own type.
    modulation = 1.0f / 7;    // the range is 0 to 7
    chord_parameter.update_mixer();
    assert(conductor.get_chord_identity().type == CHORD::SUS4 && conductor.get_chord_type() == CHORD::SUS2);
    assert(chord_parameter.getCurrentDataValue() == CHORD::SUS2);
    assert(std::strcmp(chord_parameter.getFormattedValue(chord_parameter.getLastOutputNormalValue()), "Sus 4") == 0);
    // A new chord arrives already modulated, in one notification.
    int before_new_chord = notifications;
    conductor.set_chord_identity({ CHORD::TRIAD, 2, 0 });
    assert(conductor.get_chord_identity().type == CHORD::SUS2);
    assert(notifications == before_new_chord + 1);
    assert(chord_parameter.getCurrentDataValue() == CHORD::TRIAD);
    // The range limits where modulation can take it.
    chord_parameter.setRangeMaximumLimit(2);
    modulation = 0.5f;    // one step of the 0 to 2 range
    chord_parameter.update_mixer();
    conductor.set_chord_type(CHORD::SEVENTH);
    assert(conductor.get_chord_identity().type == CHORD::SUS4 && conductor.get_chord_type() == CHORD::SEVENTH);
    // Set by hand, it changes the chord's own type.
    modulation = 0;
    chord_parameter.setRangeMaximumLimit(NUMBER_CHORDS - 1);
    chord_parameter.update_mixer();
    chord_parameter.updateValueFromData(CHORD::NINTH);
    assert(conductor.get_chord_type() == CHORD::NINTH && conductor.get_chord_identity().type == CHORD::NINTH);

    // Degree and inversion are offsets from the current chord, so the chord itself isn't changed.
    ConductorChordDegreeParameter degree_parameter(&conductor);
    ConductorChordInversionParameter inversion_parameter(&conductor);
    conductor.set_chord_identity({ CHORD::TRIAD, 1, 1 });
    degree_parameter.update_mixer();
    inversion_parameter.update_mixer();
    assert(!conductor.get_chord_identity().diff({ CHORD::TRIAD, 1, 1 }));
    assert(std::strcmp(degree_parameter.getFormattedValue(), "0") == 0);
    modulation = 2.0f / 12;    // the degree range is -6 to +6
    degree_parameter.update_mixer();
    assert(conductor.get_chord_identity().degree == 3 && conductor.get_chord_degree() == 1);
    assert(degree_parameter.getCurrentDataValue() == 0);
    modulation = -1.0f / 8;    // the inversion range is -4 to +4
    inversion_parameter.update_mixer();
    assert(conductor.get_chord_identity().inversion == 0 && conductor.get_chord_inversion() == 1);
    // A new chord that matches the modulated one still gets the offset, in one notification.
    before_new_chord = notifications;
    conductor.set_chord_identity({ CHORD::TRIAD, 3, 2 });
    assert(!conductor.get_chord_identity().diff({ CHORD::TRIAD, 5, 1 }));
    assert(notifications == before_new_chord + 1);
    // Set by hand with no modulation, it stays as a fixed offset.
    modulation = 0;
    degree_parameter.update_mixer();
    inversion_parameter.update_mixer();
    assert(!conductor.get_chord_identity().diff({ CHORD::TRIAD, 3, 2 }));
    inversion_parameter.updateValueFromData(1);
    assert(conductor.get_chord_identity().inversion == 3);
    assert(std::strcmp(inversion_parameter.getFormattedValue(), "+1") == 0);
    std::puts("Harmony parameter synchronization checks passed.");
}
`;

const temporary = fs.mkdtempSync(path.join(os.tmpdir(), 'harmony-walk-'));
try {
    const sourcePath = path.join(temporary, 'test.cpp');
    const binary = path.join(temporary, process.platform === 'win32' ? 'test.exe' : 'test');
    fs.writeFileSync(sourcePath, source);
    const compiler = process.env.CXX || 'g++';
    const args = ['-std=c++17', '-DARDUINO', '-DCORE_TEENSY', '-DENABLE_SCALES',
        ...(process.env.SCALE_SELECTOR_SMOOTH_ORDER ? ['-DSCALE_SELECTOR_SMOOTH_ORDER'] : []), '-include', 'cctype',
        '-I' + path.join(root, 'include'), '-I' + path.join(root, 'test/native/stubs'),
        '-I' + path.join(parameters, 'include'), '-I' + path.join(root, '../foundling/include'),
        '-ffunction-sections', '-fdata-sections', sourcePath, path.join(root, 'src/scales.cpp'),
        '-Wl,--gc-sections', '-o', binary];
    const compiled = spawnSync(compiler, args, { stdio: 'inherit' });
    if (compiled.error || compiled.status !== 0) throw compiled.error || new Error('Compilation failed');
    const result = spawnSync(binary, [], { stdio: 'inherit' });
    if (result.error || result.status !== 0) throw result.error || new Error(`Test failed (status ${result.status}, signal ${result.signal})`);
} finally {
    fs.rmSync(temporary, { recursive: true, force: true });
}