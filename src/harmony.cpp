#include "harmony.h"

struct scale_intervals_t {
	int8_t semitones[NUMBER_SCALE_INDEXES][PITCHES_PER_SCALE];
};
static constexpr scale_intervals_t make_scale_intervals() {
	scale_intervals_t table {};
	for (int scale = 0 ; scale < NUMBER_SCALE_INDEXES ; scale++)
		for (int step = 0 ; step < PITCHES_PER_SCALE ; step++)
			table.semitones[scale][step] = get_scale_step_interval(scale, step);
	return table;
}
static constexpr scale_intervals_t scale_intervals = make_scale_intervals();

// Semitones above the key's root. Steps of 7 and up carry on into the next octaves.
static int get_interval(scale_index_t scale_number, int step) {
	return scale_intervals.semitones[scale_number][step % PITCHES_PER_SCALE]
		+ 12 * (step / PITCHES_PER_SCALE);
}

static bool is_listed_chord(CHORD::Type type) {
	return type >= 0 && type < (int)NUMBER_CHORDS;
}

int get_chord_steps(CHORD::Type type, int inversion, int steps[PITCHES_PER_CHORD]) {
	if (!is_listed_chord(type))
		return 0;
	if (inversion < 0)
		inversion = 0;

	// Inversions beyond the number of tones carry on upwards, raising the lowest tones a second time.
	// The steps have to be sorted, not just rotated, because a ninth spans more than an octave.
	const chord_t &shape = chords[type];
	for (int tone = 0 ; tone < shape.num_tones ; tone++) {
		int octaves_raised = inversion / shape.num_tones;
		if (tone < inversion % shape.num_tones)
			octaves_raised += 1;
		const int raised_step = shape.degree_number[tone] + octaves_raised * PITCHES_PER_SCALE;

		int position = tone;
		while (position > 0 && steps[position - 1] > raised_step) {
			steps[position] = steps[position - 1];
			--position;
		}
		steps[position] = raised_step;
	}
	return shape.num_tones;
}

bool harmony_t::has_chord() const {
	return has_key()
		&& chord.degree >= 1
		&& chord.degree <= PITCHES_PER_SCALE
		&& is_listed_chord(chord.type);
}

pitch_set_t harmony_t::scale_tones() const {
	if (!has_key())
		return pitch_set_t::all();
	pitch_set_t tones;
	if (scale.scale_number < NUMBER_SCALE_MODES) {
		for (int step = 0 ; step < PITCHES_PER_SCALE ; step++)
			tones.add(scale.root_note + get_interval(scale.scale_number, step));
		return tones;
	}

	const uint16_t notes = extra_scales[scale.scale_number - NUMBER_SCALE_MODES].notes;
	for (int interval = 0 ; interval < 12 ; interval++)
		if ((notes >> interval) & 1)
			tones.add(scale.root_note + interval);
	return tones;
}

pitch_set_t harmony_t::chord_scale_tones() const {
	if (!has_key())
		return pitch_set_t::all();
	pitch_set_t tones;
	for (int step = 0 ; step < PITCHES_PER_SCALE ; step++)
		tones.add(scale.root_note + get_interval(get_chord_source_scale(), step));
	return tones;
}

pitch_set_t harmony_t::chord_tones() const {
	pitch_set_t tones;
	if (!has_chord())
		return tones;
	const chord_t &shape = chords[chord.type];
	for (int tone = 0 ; tone < shape.num_tones ; tone++)
		tones.add(scale.root_note + get_interval(get_chord_source_scale(), chord.degree - 1 + shape.degree_number[tone]));
	return tones;
}

int harmony_t::degree_of(int pitch) const {
	if (!has_key() || pitch < 0)
		return 0;
	for (int step = 0 ; step < PITCHES_PER_SCALE ; step++)
		if ((scale.root_note + get_interval(get_chord_source_scale(), step)) % 12 == pitch % 12)
			return step + 1;
	return 0;
}

int harmony_t::scale_note_count() const {
	if (!has_key())
		return 0;
	int count = 0;
	for (int pitch = 0 ; pitch < 12 ; pitch++)
		if (scale_tones().contains(pitch))
			count++;
	return count;
}

int8_t harmony_t::scale_note(int number, int octave) const {
	if (number < 1 || number > scale_note_count())
		return NOTE_OFF;
	const pitch_set_t tones = scale_tones();
	int interval = 0;
	while (number > 1) {
		interval++;
		if (tones.contains(scale.root_note + interval))
			number--;
	}
	const int pitch = scale.root_note + interval + octave * 12;
	if (pitch < 0 || pitch > 127)
		return NOTE_OFF;
	return pitch;
}

int harmony_t::get_interval_above_degree(int degree, int steps) const {
	return get_interval(get_chord_source_scale(), degree - 1 + steps)
		- get_interval(get_chord_source_scale(), degree - 1);
}

int8_t harmony_t::degree_pitch(int degree, int octave) const {
	if (!has_key() || degree < 1 || degree > PITCHES_PER_SCALE)
		return NOTE_OFF;
	const int pitch = scale.root_note + get_interval(get_chord_source_scale(), degree - 1) + octave * 12;
	if (pitch < 0 || pitch > 127)
		return NOTE_OFF;
	return pitch;
}

chord_notes_t harmony_t::chord_notes(int octave) const {
	return chord_on(degree_pitch(chord.degree, octave), chord.type, chord.inversion);
}

chord_notes_t harmony_t::chord_on(int8_t pitch, CHORD::Type type, int8_t inversion) const {
	chord_notes_t result;
	const int degree = degree_of(pitch);
	if (degree == 0 || !is_listed_chord(type))
		return result;

	int steps[PITCHES_PER_CHORD];
	const int count = get_chord_steps(type, inversion, steps);
	for (int tone = 0 ; tone < count ; tone++) {
		const int note = pitch + get_interval_above_degree(degree, steps[tone]);
		if (note > 127)
			break;
		// inverted octave chords can put two tones on one pitch
		if (note == result.topline())
			continue;
		result.notes[result.count++] = note;
	}
	return result;
}

harmony_t harmony_setting_t::resolve(const harmony_t &global) const {
	harmony_t result = { scale, chord };
	if (result.scale.root_note == SCALE_GLOBAL_ROOT)
		result.scale.root_note = global.scale.root_note;
	if (result.scale.scale_number == SCALE_GLOBAL)
		result.scale.scale_number = global.scale.scale_number;
	if (result.scale.scale_number == SCALE_GLOBAL)
		result.scale.scale_number = SCALE_FIRST;

	if (result.chord.type == CHORD::GLOBAL)
		result.chord.type = global.chord.type;
	if (result.chord.type == CHORD::GLOBAL)
		result.chord.type = CHORD::TRIAD;
	if (result.chord.degree == -1) {
		// the global chord, so borrowed from wherever that is
		result.chord.degree = global.chord.degree;
		result.chord.borrowed_scale = global.chord.borrowed_scale;
	}
	if (result.chord.inversion == CHORD_GLOBAL_INVERSION)
		result.chord.inversion = global.chord.inversion;
	if (result.chord.inversion < 0)
		result.chord.inversion = 0;
	return result;
}

int8_t snap_pitch(
	int8_t pitch,
	pitch_set_t allowed,
	snap_t how,
	int max_distance
) {
	if (pitch < 0 || allowed.empty())
		return NOTE_OFF;

	int above = pitch;
	while (!allowed.contains(above))
		above++;
	int below = pitch;
	while (below >= 0 && !allowed.contains(below))
		below--;

	const int distance_up = above - pitch;
	const int distance_down = pitch - below;
	const bool can_go_up = above <= 127 && distance_up <= max_distance;
	const bool can_go_down = below >= 0 && distance_down <= max_distance;

	bool go_up = can_go_up;
	if (can_go_up && can_go_down) {
		if (how == snap_t::DOWN)
			go_up = false;
		else if (how == snap_t::NEAREST)
			go_up = distance_up <= distance_down;
	}

	if (go_up)
		return above;
	if (can_go_down)
		return below;
	return NOTE_OFF;
}

pitch_set_t quantiser_t::get_allowed_tones(const harmony_t &harmony) const {
	switch (get_effective_mode(harmony)) {
		case QUANTISE_MODE_SCALE:
			return harmony.scale_tones();
		case QUANTISE_MODE_CHORD:
			return harmony.chord_tones();
		default:
			return pitch_set_t::all();
	}
}

int8_t quantiser_t::apply(int8_t pitch, const harmony_t &harmony) const {
	if (pitch < 0)
		return NOTE_OFF;
	const pitch_set_t allowed = get_allowed_tones(harmony);
	if (get_effective_mode(harmony) != QUANTISE_MODE_CHORD)
		return snap_pitch(pitch, allowed);

	const int8_t snapped = snap_pitch(pitch, allowed, snap_t::NEAREST, chord_range);
	if (snapped == NOTE_OFF && !drop_out_of_range)
		return pitch;
	return snapped;
}
