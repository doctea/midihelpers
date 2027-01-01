// conductor.h
// Central coordinator for timekeeping (clock, BPM, time signature) and
// harmonic context (key, scale, quantisation, global chord).
//
// Always compiled in; there is no flag to turn it off. ENABLE_SCALES, ENABLE_STORAGE,
// ENABLE_SCREEN and ENABLE_PARAMETERS control which parts of it are included.
//
// Persistence: when ENABLE_STORAGE is defined, Conductor inherits from
// SHDynamic and registers its settings so they can be saved/loaded via
// saveloadlib. Settings scopes:
//   SL_SCOPE_SYSTEM  — clock_mode
//   SL_SCOPE_PROJECT — bpm, time_signature, scale root+type, chord identity
//   SL_SCOPE_SCENE   — none currently, but could be used for song-section-specific settings like quantise on/off
#pragma once

#include "bpm.h"
#include "clock.h"

#include "GenericList.h"
#include <functional-vlpp.h>

#ifdef ENABLE_SCALES
    #include "scales.h"
#endif

#ifdef ENABLE_STORAGE
    #include "saveload_settings.h"
#endif

// Forward declaration for create_menu_items. Full types resolved in menu_conductor.cpp.
#ifdef ENABLE_SCREEN
    class Menu;

    enum conductor_menu_options_t {
        COMBINE_NONE = 0,
        COMBINE_TIME_SIG_WITH_TRANSPORT = 1 << 0,  // combine time signature and scale settings into a single "Muse" page
        COMBINE_HARMONY_WITH_TIME_SIG = 1 << 1, // combine harmony and time signature settings into a single "Muse" page
        COMBINE_ALL = 0xFF
    };
#endif

#if defined(ENABLE_PARAMETERS) && defined(ENABLE_SCALES)
    class FloatParameter;
    class ParameterList;
#endif

class Conductor
    #ifdef ENABLE_STORAGE
        : public SHDynamic<0, 10>
    #endif
{
#if defined(ENABLE_PARAMETERS) && defined(ENABLE_SCALES)
private:
    ParameterList *harmony_parameters = nullptr;
#endif

public:
    // ── Construction ────────────────────────────────────────────────────────
#if defined(ENABLE_PARAMETERS) && defined(ENABLE_SCALES)
    Conductor();
#else
    Conductor() {
        #ifdef ENABLE_STORAGE
            this->set_path_segment("Conductor");
        #endif
        #ifdef ENABLE_SCALES
            set_global_scale_identity_target(&this->global_scale_identity);
            set_global_chord_identity_target(&this->global_chord_identity);
        #endif
    }
#endif

    #if defined(ENABLE_PARAMETERS) && defined(ENABLE_SCALES)
        ParameterList *get_parameters();
    #endif
    #if defined(ENABLE_PARAMETERS) && defined(ENABLE_SCALES) && defined(ENABLE_STORAGE)
        void register_harmony_parameters_as_children();
    #endif

    // ── Harmony-change notification ────────────────────────────────────────
    #ifdef ENABLE_SCALES
        // Callback signature: void(const scale_identity_t&, const chord_identity_t&)
        using harmony_change_cb_t = vl::Func<void(const scale_identity_t&, const chord_identity_t&)>;

        // Register a subscriber. Callback is fired whenever scale root/type,
        // chord degree/type/inversion, or quantise flags change.
        void register_harmony_change_callback(harmony_change_cb_t cb) {
            _harmony_callbacks.add(cb);
        }
    #endif // ENABLE_SCALES

    // ── Time-signature-change notification ────────────────────────────────
    #ifdef ENABLE_TIME_SIGNATURE
        // Callback signature: void(time_sig_t time_sig)
        using time_sig_change_cb_t = vl::Func<void(time_sig_t)>;

        // Register a subscriber. Callback is fired whenever numerator or
        // denominator changes to a new value.
        void register_time_sig_change_callback(time_sig_change_cb_t cb) {
            _time_sig_callbacks.add(cb);
        }
    #endif // ENABLE_TIME_SIGNATURE

    // ── Clock source ────────────────────────────────────────────────────────
    ClockMode get_clock_mode() const { return clock_mode; }
    void set_clock_mode(ClockMode m) { change_clock_mode(m); }

    // Cast helpers for saveloadlib (stores as int)
    int get_clock_mode_int() const { return (int)clock_mode; }
    void set_clock_mode_int(int m) { change_clock_mode((ClockMode)m); }

    // ── BPM ─────────────────────────────────────────────────────────────────
    float get_bpm_value() const { return get_bpm(); }
    void  set_bpm_value(float v) { set_bpm(v); }

    // ── Playback state ───────────────────────────────────────────────────────
    bool is_playing() const { return playing; }
    void start()    { clock_start(); }
    void stop()     { clock_stop(); }
    void continue_play() { clock_continue(); }

    // ── Song position (ticks) ───────────────────────────────────────────────
    uint32_t get_ticks() const { return ticks; }

    // ── Time signature ──────────────────────────────────────────────────────
    #ifdef ENABLE_TIME_SIGNATURE
        uint8_t get_numerator()   const { return ::get_time_signature_numerator(); }
        uint8_t get_denominator() const { return ::get_time_signature_denominator(); }
        void set_numerator(uint8_t v)   { set_time_signature({v, ::get_time_signature_denominator()}); }
        void set_denominator(uint8_t v) { set_time_signature({::get_time_signature_numerator(), v}); }
        void set_time_signature(time_sig_t time_sig) {
            // denominator validation (prevent divide-by-zero or odd denominators)
            if (time_sig.denominator == 0)       time_sig.denominator = 2;
            if (time_sig.denominator % 2 != 0)   time_sig.denominator = 4;
            if (current_time_signature.numerator == time_sig.numerator && current_time_signature.denominator == time_sig.denominator) return;
            ::set_time_signature(time_sig);  // current_time_signature is the single source of truth
            notify_time_sig_changed(time_sig);
        }
        time_sig_t get_time_signature() const { return ::get_time_signature(); }

        // // int wrappers for saveloadlib
        // int get_numerator_int()   const { return (int)get_time_signature_numerator(); }
        // int get_denominator_int() const { return (int)get_time_signature_denominator(); }
        // void set_numerator_int(int v)   { set_numerator((uint8_t)v); }
        // void set_denominator_int(int v) { set_denominator((uint8_t)v); }
    #endif

    // ── Global key / scale ──────────────────────────────────────────────────
    #ifdef ENABLE_SCALES
        int8_t get_scale_root() const { return global_scale_identity.root_note; }
        void   set_scale_root(int8_t r) { if (global_scale_identity.root_note == r) return; global_scale_identity.root_note = r; notify_harmony_changed(); }

        scale_index_t get_scale_type() const { return global_scale_identity.scale_number; }
        void          set_scale_type(scale_index_t t) { if (global_scale_identity.scale_number == t) return; global_scale_identity.scale_number = t; notify_harmony_changed(); }

        const scale_identity_t& get_scale_identity() const { return global_scale_identity; }
        void set_scale_identity(int8_t root, scale_index_t type) {
            if (global_scale_identity.root_note == root && global_scale_identity.scale_number == type) return;
            global_scale_identity.root_note = root;
            global_scale_identity.scale_number = type;
            notify_harmony_changed();
        }

        quantise_mode_t get_global_quantise_mode() const { return global_quantise_mode; }
        void set_global_quantise_mode(quantise_mode_t mode) { if (global_quantise_mode == mode) return; global_quantise_mode = mode; notify_harmony_changed(); }

        // ── Global chord ─────────────────────────────────────────────────────
        // There are two versions of the global chord:
        //  - the base chord is the one that was set, by the arranger or a menu. The get/set functions
        //    for degree, type and inversion use it, and it is the one that gets saved.
        //  - get_chord_identity() is the chord in effect: the base chord plus the type modulation and the
        //    degree and inversion offsets. Quantisers, arps, displays and harmony-change callbacks all use this one.
        int8_t      get_chord_degree()    const { return base_chord_identity.degree; }
        CHORD::Type get_chord_type()      const { return base_chord_identity.type; }
        int8_t      get_chord_inversion() const { return base_chord_identity.inversion; }

        scale_index_t get_chord_borrowed_scale() const { return base_chord_identity.borrowed_scale; }

        int8_t      get_chord_root()      const { 
            return get_harmony().degree_pitch(global_chord_identity.degree);
        }

        void set_chord_degree(int8_t d)        { base_chord_identity.degree    = d;   refresh_global_chord(); }
        void set_chord_type(CHORD::Type t)     { base_chord_identity.type      = t;   refresh_global_chord(); }
        // build the chord from another scale on the key's root; SCALE_GLOBAL for the key's own
        void set_chord_borrowed_scale(scale_index_t s) { base_chord_identity.borrowed_scale = s; refresh_global_chord(); }
        void set_chord_inversion(int8_t inv)   { base_chord_identity.inversion = inv; refresh_global_chord(); }

        // Offsets added to whatever the base chord is, for modulation. Degrees wrap around the scale
        // (7 + 1 = 1); inversions stop at the lowest and highest. No effect when no chord is set.
        int8_t      get_chord_degree_offset()    const { return chord_degree_offset; }
        int8_t      get_chord_inversion_offset() const { return chord_inversion_offset; }
        void set_chord_degree_offset(int8_t offset)    { chord_degree_offset    = offset; refresh_global_chord(); }
        void set_chord_inversion_offset(int8_t offset) { chord_inversion_offset = offset; refresh_global_chord(); }

        // Chord type modulation: moves the base chord's type by this many steps, staying within
        // lowest..highest (the modulation range). The base type is pulled into the range first.
        // 0 steps leaves the type alone, even if it's outside the range.
        int8_t get_chord_type_modulation() const { return chord_type_modulation; }
        void set_chord_type_modulation(
            int8_t steps,
            int8_t lowest,
            int8_t highest
        ) {
            chord_type_modulation = steps;
            chord_type_lowest = lowest;
            chord_type_highest = highest;
            refresh_global_chord();
        }

        const chord_identity_t& get_chord_identity() const { return global_chord_identity; }
        void set_chord_identity(const chord_identity_t& c, bool requantise_immediately = true) { 
            base_chord_identity = c; 
            refresh_global_chord(); 
        }

        // The key and the chord in effect, together.
        harmony_t get_harmony() const {
            return { global_scale_identity, global_chord_identity };
        }

        // The global quantise mode as a quantiser: conductor->get_quantiser().apply(pitch, conductor->get_harmony())
        quantiser_t get_quantiser() const {
            quantiser_t quantiser;
            quantiser.mode = global_quantise_mode;
            return quantiser;
        }
    #endif // ENABLE_SCALES

    // ── Menu integration ────────────────────────────────────────────────────
    // Call from setup_menu() after including mymenu/menu_conductor.h.
    // Defined in src/menu_conductor.cpp.
    #ifdef ENABLE_SCREEN
        void make_menu_items(Menu *menu, conductor_menu_options_t options = conductor_menu_options_t::COMBINE_NONE);
    #endif // ENABLE_SCREEN

    // ── saveloadlib integration ─────────────────────────────────────────────
    #ifdef ENABLE_STORAGE
        void setup_saveable_settings() override {
            if (saveable_settings_setup) return;
            saveable_settings_setup = true;

            #if defined(ENABLE_PARAMETERS) && defined(ENABLE_SCALES) && defined(ENABLE_STORAGE)
                register_harmony_parameters_as_children();
            #endif

            // BPM — project scope
            register_setting(
                new LSaveableSetting<float>(
                    "bpm", "BPM", nullptr,
                    [this](float v) { set_bpm_value(v); },
                    [this]() -> float { return get_bpm_value(); }
                ),
                SL_SCOPE_PROJECT
            );

            // Clock mode — system scope (survives project changes)
            register_setting(
                new LSaveableSetting<int>(
                    "clock_mode", "Clock", nullptr,
                    [this](int v) { set_clock_mode_int(v); },
                    [this]() -> int { return get_clock_mode_int(); }
                ),
                SL_SCOPE_SYSTEM
            );

            #ifdef ENABLE_TIME_SIGNATURE
                register_setting(
                    new LSaveablePairSetting<uint8_t, uint8_t>(
                        "time_sig", "Time Signature",
                        [this](uint8_t num, uint8_t den) { set_time_signature({num, den}); },
                        [this]() -> uint8_t { return get_numerator(); },
                        [this]() -> uint8_t { return get_denominator(); }
                    ),
                    SL_SCOPE_PROJECT | SL_SCOPE_SCENE
                );
            #endif

            #ifdef ENABLE_SCALES
                register_setting(
                    new LSaveableSetting<quantise_mode_t>(
                        "Global quantise mode",
                        "Quantise",
                        &this->global_quantise_mode,
                        [=](quantise_mode_t value) -> void {
                            this->set_global_quantise_mode((quantise_mode_t)constrain((int)value, (int)QUANTISE_MODE_NONE, (int)QUANTISE_MODE_CHORD));
                        },
                        [=](void) -> quantise_mode_t {
                            return this->get_global_quantise_mode();
                        }
                    ), SL_SCOPE_SCENE | SL_SCOPE_CLIP | SL_SCOPE_PROJECT
                );

                register_setting(
                    new LSaveableSetting<int>(
                        "global_scale_root", "Key/Scale", nullptr,
                        [this](int v) { set_scale_root((int8_t)v); },
                        [this]() -> int { return (int)get_scale_root(); }
                    ),
                    SL_SCOPE_PROJECT
                );
                register_setting(
                    new LSaveableSetting<int>(
                        "global_scale_type", "Key/Scale", nullptr,
                        [this](int v) { set_scale_type((scale_index_t)v); },
                        [this]() -> int { return (int)get_scale_type(); }
                    ),
                    SL_SCOPE_PROJECT
                );
                register_setting(
                    new LSaveableSetting<int>(
                        "chord_degree", "Global chord", nullptr,
                        [this](int v) { set_chord_degree((int8_t)v); },
                        [this]() -> int { return (int)get_chord_degree(); }
                    ),
                    SL_SCOPE_PROJECT
                );
                register_setting(
                    new LSaveableSetting<int>(
                        "chord_type", "Global chord", nullptr,
                        [this](int v) { set_chord_type((CHORD::Type)v); },
                        [this]() -> int { return (int)get_chord_type(); }
                    ),
                    SL_SCOPE_PROJECT
                );
                register_setting(
                    new LSaveableSetting<int>(
                        "chord_inversion", "Global chord", nullptr,
                        [this](int v) { set_chord_inversion((int8_t)v); },
                        [this]() -> int { return (int)get_chord_inversion(); }
                    ),
                    SL_SCOPE_PROJECT
                );

                // global chord settings
                register_setting(new LSaveableSetting<CHORD::Type>(
                        "Global chord type",
                        "Chord",
                        nullptr,
                        [this](CHORD::Type v) { base_chord_identity.type = v; refresh_global_chord(false); },
                        [this]() -> CHORD::Type { return base_chord_identity.type; }
                    ), SL_SCOPE_SCENE | SL_SCOPE_CLIP | SL_SCOPE_PROJECT  // allow global chord type state to be saved at scene or project level, since it's more of a preference setting than a performance setting
                );
                register_setting(new LSaveableSetting<int8_t>(
                        "Global chord degree",
                        "Chord",
                        nullptr,
                        [this](int8_t v) {
                            base_chord_identity.degree = v;
                            // files from before borrowed chords don't say, so start from not borrowed
                            base_chord_identity.borrowed_scale = SCALE_GLOBAL;
                            refresh_global_chord(false);
                        },
                        [this]() -> int8_t { return base_chord_identity.degree; }
                    ), SL_SCOPE_SCENE | SL_SCOPE_CLIP | SL_SCOPE_PROJECT  // allow global chord degree state to be saved at scene or project level, since it's more of a preference setting than a performance setting
                );
                register_setting(new LSaveableSetting<int8_t>(
                        "Global chord inversion",
                        "Chord",
                        nullptr,
                        [this](int8_t v) { base_chord_identity.inversion = v; refresh_global_chord(false); },
                        [this]() -> int8_t { return base_chord_identity.inversion; }
                    ), SL_SCOPE_SCENE | SL_SCOPE_CLIP | SL_SCOPE_PROJECT  // allow global chord inversion state to be saved at scene or project level, since it's more of a preference setting than a performance setting
                );
                register_setting(new LSaveableSetting<int>(
                        "Global chord borrowed from",
                        "Chord",
                        nullptr,
                        [this](int v) { base_chord_identity.borrowed_scale = (scale_index_t)v; refresh_global_chord(false); },
                        [this]() -> int { return base_chord_identity.borrowed_scale; }
                    ), SL_SCOPE_SCENE | SL_SCOPE_CLIP | SL_SCOPE_PROJECT    // after the degree, which resets it
                );
            #endif // ENABLE_SCALES
        }
    #endif // ENABLE_STORAGE

// private:
    #ifdef ENABLE_TIME_SIGNATURE
        GenericList<time_sig_change_cb_t> _time_sig_callbacks;

        void notify_time_sig_changed(time_sig_t ts) {
            for (auto& cb : _time_sig_callbacks) cb(ts);
        }
    #endif // ENABLE_TIME_SIGNATURE

    #ifdef ENABLE_SCALES
        quantise_mode_t global_quantise_mode = QUANTISE_MODE_NONE;
        scale_identity_t global_scale_identity = {SCALE_MAJOR, SCALE_ROOT_C};
        chord_identity_t base_chord_identity = {CHORD::TRIAD, -1, 0};      // as set, and as saved
        chord_identity_t global_chord_identity = {CHORD::TRIAD, -1, 0};    // in effect: don't write to this directly
        int8_t chord_type_modulation = 0;
        int8_t chord_type_lowest = 0;
        int8_t chord_type_highest = NUMBER_CHORDS - 1;
        int8_t chord_degree_offset = 0;
        int8_t chord_inversion_offset = 0;

        // Wrap a value that may be below 0 into 0..count-1.
        static int wrap_chord_value(int value, int count) {
            return ((value % count) + count) % count;
        }

        // Work out the chord in effect from the base chord and the offsets.
        void refresh_global_chord(bool notify = true) {
            chord_identity_t chord = base_chord_identity;
            if (chord.is_valid_chord()) {
                const bool is_listed_type = chord.type >= 0 && chord.type < (int)NUMBER_CHORDS;
                if (
                    chord_type_modulation != 0
                    && is_listed_type
                ) {
                    const int type = constrain(chord.type, chord_type_lowest, chord_type_highest);
                    chord.type = constrain(type + chord_type_modulation, chord_type_lowest, chord_type_highest);
                }
                if (chord_degree_offset != 0)
                    chord.degree = wrap_chord_value(chord.degree - 1 + chord_degree_offset, PITCHES_PER_SCALE) + 1;
                if (chord_inversion_offset != 0)
                    chord.inversion = constrain(chord.inversion + chord_inversion_offset, 0, MAX_INVERSIONS);
            }

            if (!global_chord_identity.diff(chord))
                return;
            global_chord_identity = chord;
            if (notify)
                notify_harmony_changed();
        }

        GenericList<harmony_change_cb_t> _harmony_callbacks;

        void notify_harmony_changed() {
            for (auto& cb : _harmony_callbacks) cb(global_scale_identity, global_chord_identity);
        }
    #endif
};

// Global singleton instance — define in exactly one .cpp:
//   #include "conductor.h"
//   Conductor *conductor = nullptr;
//
// Then declare extern in other files:
//   extern Conductor *conductor;
extern Conductor *conductor;
