#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Arduino.h"
#include "scales.h"

SerialStub Serial;
const char *note_names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

static void require(bool condition, const char *message, int index) {
    if (!condition) {
        std::fprintf(stderr, "%s at %d\n", message, index);
        std::exit(EXIT_FAILURE);
    }
}

static unsigned pitch_mask(int root, scale_index_t scale) {
    unsigned mask = 0;
    for (int degree = 0; degree < PITCHES_PER_SCALE; ++degree)
        mask |= 1u << ((root + scales[scale]->valid_chromatic_pitches[degree]) % 12);
    return mask;
}

static bool one_semitone_change(unsigned before, unsigned after) {
    const unsigned removed = before & ~after;
    const unsigned added = after & ~before;
    if (__builtin_popcount(removed) != 1 || __builtin_popcount(added) != 1)
        return false;
    return (((removed << 1) | (removed >> 11) | (removed >> 1) | (removed << 11)) & 0xfff & added) != 0;
}

int main() {
    bool seen[12][35] = {};
    require(NUMBER_SCALES == 41 && NUMBER_SCALE_SMOOTH_ORDER == NUMBER_SCALES, "Unexpected scale count", 0);
    for (int index = 0; index < HARMONY_WALK_LENGTH; ++index) {
        int8_t root, next_root;
        scale_index_t scale, next_scale;
        require(harmony_walk_get(index, root, scale), "Missing walk state", index);
        require(root >= 0 && root < 12 && scale >= 0 && scale < 35, "Invalid walk state", index);
        require(!seen[root][scale], "Duplicate walk state", index);
        seen[root][scale] = true;
        require(harmony_walk_find_index(root, scale) == index, "Incorrect reverse lookup", index);
        require(harmony_walk_get(index + 1, next_root, next_scale), "Missing next state", index);
        require(one_semitone_change(pitch_mask(root, scale), pitch_mask(next_root, next_scale)), "Walk does not move one note by a semitone", index);
        if (root != next_root)
            require(!(pitch_mask(next_root, next_scale) & (1u << root)) && (pitch_mask(root, scale) & (1u << next_root)) == 0, "Tonic changed unexpectedly", index);
    }

    bool scale_seen[41] = {};
    for (size_t position = 0; position < NUMBER_SCALE_SMOOTH_ORDER; ++position) {
        const scale_index_t scale = scale_smooth_order[position];
        require(scale >= 0 && scale < 41 && !scale_seen[scale], "Invalid smooth order", position);
        scale_seen[scale] = true;
        #ifdef SCALE_SELECTOR_SMOOTH_ORDER
            require(get_scale_for_selector_position(position) == scale, "Incorrect smooth selector order", position);
        #else
            require(get_scale_for_selector_position(position) == (scale_index_t)position, "Incorrect default selector order", position);
        #endif
        if (position > 0 && position < 35)
            require(one_semitone_change(pitch_mask(0, scale_smooth_order[position - 1]), pitch_mask(0, scale)), "Smooth order is not a semitone step", position);
    }

    require(std::strcmp(scales[19]->label, "Lydian.Aug.#2") == 0, "Incorrect harmonic major label", 19);
    require(std::strcmp(scales[26]->label, "Lydian.#2") == 0, "Incorrect harmonic minor label", 26);
    int8_t first_root, wrapped_root;
    scale_index_t first_scale, wrapped_scale;
    require(harmony_walk_get(HARMONY_WALK_LENGTH - 1, first_root, first_scale) && harmony_walk_get(-1, wrapped_root, wrapped_scale), "Negative wrap failed", -1);
    require(first_root == wrapped_root && first_scale == wrapped_scale, "Negative wrap differs", -1);
    require(harmony_walk_find_index(-1, 0) == -1 && harmony_walk_find_index(0, -1) == -1 && harmony_walk_find_index(0, 35) == -1 && harmony_walk_find_index(0, 41) == -1, "Invalid lookup accepted", -1);
    std::puts("Harmony walk and smooth scale order checks passed.");
}