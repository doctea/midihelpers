#pragma once

// Event-driven chord renderer reused across outputs (timing/triggering now lives outside this class).
#if defined(ENABLE_SCALES)

#include "shared_debug.h"
#include <Arduino.h>

#include "bpm.h"
#include "scales.h"

#include "functional-vlpp.h"

#ifdef ENABLE_SCREEN
    #include "mymenu/menuitems_scale.h"
    #include "mymenu/menuitems_harmony.h"
#endif

#ifdef ENABLE_STORAGE
    #include "saveload_settings.h"
#endif
class ChordPlayer 
#ifdef ENABLE_STORAGE
    : public SHDynamic<0, 6> // no children; core chord/scale/playback settings
#endif
    {
    public:

        using setter_func_def = vl::Func<void(int8_t channel, int8_t note, int8_t velocity)>;
        setter_func_def receive_note_on, receive_note_off;
        setter_func_def receive_note_on_bass, receive_note_off_bass;
        setter_func_def receive_note_on_topline, receive_note_off_topline;

        ChordPlayer(
            setter_func_def receive_note_on, 
            setter_func_def receive_note_off, 
            setter_func_def receive_note_on_bass = [](int8_t channel, int8_t note, int8_t velocity) -> void {}, 
            setter_func_def receive_note_off_bass = [](int8_t channel, int8_t note, int8_t velocity) -> void {},
            setter_func_def receive_note_on_topline = [](int8_t channel, int8_t note, int8_t velocity) -> void {},
            setter_func_def receive_note_off_topline = [](int8_t channel, int8_t note, int8_t velocity) -> void {}
        ) {
            this->receive_note_on = receive_note_on;
            this->receive_note_off = receive_note_off;
            this->receive_note_on_bass = receive_note_on_bass;
            this->receive_note_off_bass = receive_note_off_bass;
            this->receive_note_on_topline = receive_note_on_topline;
            this->receive_note_off_topline = receive_note_off_topline;

            #ifdef ENABLE_STORAGE
                this->set_path_segment("ChordPlayer");
            #endif
        }
        bool debug = false;

        bool is_playing_chord = false;
        bool is_playing_bass = false;
        bool is_playing_topline = false;
        int8_t current_note = NOTE_OFF;
        int8_t current_bass_note = NOTE_OFF, current_topline_note = NOTE_OFF;
        CHORD::Type last_chord = CHORD::NONE, current_chord = CHORD::NONE, selected_chord_number = CHORD::TRIAD;
        int8_t inversion = 0;

        chord_instance_t current_chord_data;
        chord_instance_t last_chord_data;

        #ifdef DEBUG_VELOCITY
            int8_t velocity = MIDI_MAX_VELOCITY;
        #endif

        // What trigger_on_for_pitch() plays for each pitch.
        enum class play_mode_t : uint8_t {
            NOTES,          // the pitch as it is
            SCALE_NOTES,    // the pitch, moved to a note in this player's key
            CHORDS          // a chord built on it, of the selected type
        };

        // When a chord changes while one is playing: true stops every note and plays the new chord
        // (the original behaviour); false leaves notes that are in both chords playing, including the
        // bass and topline notes, and only stops and starts the ones that differ.
        bool retrigger_held_notes = true;
        void set_retrigger_held_notes(bool retrigger) {
            this->retrigger_held_notes = retrigger;
        }
        bool is_retrigger_held_notes() {
            return this->retrigger_held_notes;
        }
        scale_index_t scale = SCALE_GLOBAL; //SCALE::MAJOR;
        int8_t scale_root = SCALE_GLOBAL_ROOT; //-1; //SCALE_ROOT_C;
 
        uint8_t channel = 0;
        #ifdef CVINPUT_CONFIGURABLE_CHANNEL
            uint8_t get_channel() { return channel; }
            void set_channel(uint8_t channel) { this->channel = channel; }
        #endif

        void set_scale(scale_index_t scale) {
            this->scale = scale;
        }
        scale_index_t get_scale() {
            return this->scale;
        }
        void set_scale_root(int8_t scale_root) {
            this->scale_root = scale_root;
        }
        int8_t get_scale_root() {
            return this->scale_root;
        }
        // This player's key, or the global one where it's set to that, with the global chord.
        harmony_t get_harmony() const {
            harmony_setting_t setting;
            setting.scale.scale_number = this->scale;
            setting.scale.root_note = this->scale_root;
            return setting.resolve(get_global_harmony());
        }
        void set_play_mode(play_mode_t play_mode) {
            if (this->play_mode == play_mode)
                return;
            trigger_off_for_pitch_because_changed(this->current_note);
            this->play_mode = play_mode;
            // files from before the play mode can have no chord type, which the menu doesn't offer
            if (
                play_mode == play_mode_t::CHORDS
                && this->selected_chord_number == CHORD::NONE
            )
                this->selected_chord_number = CHORD::TRIAD;
        }
        play_mode_t get_play_mode() const {
            return this->play_mode;
        }

        int8_t get_inversion() {
            return inversion;
        }
        void set_inversion(int8_t inversion) {
            /*if (this->inversion!=inversion)
                Serial.printf("%s#set_inversion(%i) (was previously %i)\n", this->get_label(), inversion, this->inversion);*/
            this->inversion = inversion;
        }
        void set_selected_chord(CHORD::Type chord) {
            /*if (this->selected_chord_number!=chord)
                Serial.printf("%s#set_selected_chord(%i) aka %s\n", this->get_label(), chord, chords[chord].label);*/
            this->selected_chord_number = chord;
        }
        CHORD::Type get_selected_chord() {
            return this->selected_chord_number;
        }

        void play_bass_note(int8_t pitch, uint8_t velocity = MIDI_MAX_VELOCITY) {
            if (is_valid_note(pitch)) {
                if (this->debug) Serial_printf("play_bass_note: Playing bass note %i (%s)\n", pitch, get_note_name_c(pitch));
                this->receive_note_on_bass(channel, pitch, velocity);
                this->current_bass_note = pitch;
                this->is_playing_bass = true;
            }
        }
        void play_topline_note(int8_t pitch, uint8_t velocity = MIDI_MAX_VELOCITY) {
            if (is_valid_note(pitch)) {
                if (this->debug) Serial_printf("play_topline_note: Playing topline note %i (%s)\n", pitch, get_note_name_c(pitch));
                this->receive_note_on_topline(channel, pitch, velocity);
                this->current_topline_note = pitch;
                this->is_playing_topline = true;
            }
        }
        void stop_bass_note() {
            if (is_valid_note(this->current_bass_note)) {
                if (this->debug) Serial_printf("stop_bass_note: Stopping bass note %i (%s)\n", this->current_bass_note, get_note_name_c(this->current_bass_note));
                this->receive_note_off_bass(channel, this->current_bass_note, 0);
            }
            this->current_bass_note = NOTE_OFF;
            this->is_playing_bass = false;
        }
        void stop_topline_note() {
            if (is_valid_note(this->current_topline_note)) {
                if (this->debug) Serial_printf("stop_topline_note: Stopping topline note %i (%s)\n", this->current_topline_note, get_note_name_c(this->current_topline_note));
                this->receive_note_off_topline(channel, this->current_topline_note, 0);
            }
            this->current_topline_note = NOTE_OFF;
            this->is_playing_topline = false;
        }

        void change_bass_note(int8_t new_note, uint8_t new_velocity) {
            if (is_valid_note(this->current_bass_note)) {
                if (this->debug) Serial_printf("change_bass_note: Changing bass note %i (%s) to %i (%s)\n", this->current_bass_note, get_note_name_c(this->current_bass_note), new_note, get_note_name_c(new_note));
                this->stop_bass_note();
                this->play_bass_note(new_note, new_velocity);
            }
        }
        void change_topline_note(int8_t new_note, uint8_t new_velocity) {
            if (is_valid_note(this->current_topline_note)) {
                if (this->debug) Serial_printf("change_topline_note: Changing topline note %i (%s) to %i (%s)\n", this->current_topline_note, get_note_name_c(this->current_topline_note), new_note, get_note_name_c(new_note));
                this->stop_topline_note();
                this->play_topline_note(new_note, new_velocity);
            }
        }

        void stop_chord() {
            if (is_valid_note(this->current_chord_data.chord_root)) {
                if (this->debug) Serial_printf("stop_chord(): Stopping chord degree root %i\n", this->current_chord_data.chord_root);
                this->stop_chord(this->current_chord_data);
            }
            //this->stop_chord(this->current_chord_data);
        }
        void stop_chord(chord_instance_t chord) {
            if (this->is_playing_chord) {
                if (this->debug) Serial_printf("stop_chord(): Stopping chord degree root %i\n", this->current_chord_data.chord_root);
                this->stop_chord(chord.chord_root, chord.chord.type, chord.chord.inversion, chord.velocity);
            }
        }

        void stop_chord(int8_t pitch, CHORD::Type chord_number = CHORD::TRIAD, int8_t inversion = 0, uint8_t velocity = 0) {
            if (debug) Serial_printf("\t---\nstop_chord: Stopping chord for %i (%s) - chord type %i, inversion %i\n", pitch, get_note_name_c(pitch), chord_number, inversion);

            // loop over the playing notes in the chord and stop them
            for (size_t i = 0 ; i < PITCHES_PER_CHORD /*&& ((n = this->current_chord_data.pitches[i]) >= 0)*/ ; i++) {
                int8_t n = this->current_chord_data.pitches[i];
                if (debug) Serial_printf("\t\tStopping chord note\t[%i/%i]: %i\t(%s)\n", i+1, PITCHES_PER_CHORD, n, get_note_name_c(n));
                if (is_valid_note(n))
                    receive_note_off(channel, n, velocity);
            }

            // stop the bass note using the receive_note_off_bass callback
            if (is_valid_note(current_bass_note)) {
                stop_bass_note();
            } else {
                if (debug) Serial_printf("\t\tNo bass note to stop\n");
            }

            // stop the topline note using the receive_note_off_topline callback
            if (is_valid_note(current_topline_note)) {
                stop_topline_note();
            } else {
                if (debug) Serial_printf("\t\tNo topline note to stop\n");
            }
            
            last_chord = this->current_chord;
            this->last_chord_data = current_chord_data;
            this->is_playing_chord = false;
            this->current_chord_data.clear();
            if (debug) Serial_println("---");
        }

        // Play some notes as a chord. The lowest also goes to the bass callbacks and the highest to the
        // topline ones. If a chord is already playing, retrigger_held_notes decides what happens to it.
        void play(const chord_notes_t &notes, uint8_t velocity = MIDI_MAX_VELOCITY) {
            this->play_notes(notes, notes.bass(), CHORD::NONE, 0, velocity);
        }
        void stop() {
            this->stop_all();
        }

        // Play a chord by its degree, in this player's key.
        void play_chord(chord_identity_t chord, uint8_t velocity = MIDI_MAX_VELOCITY) {
            resolve_global_chord(chord.type, chord.inversion);
            harmony_t harmony = this->get_harmony();
            harmony.chord = chord;      // it might be borrowed from a different scale than the global chord
            const int8_t root = harmony.degree_pitch(chord.degree);
            this->play_notes(
                harmony.chord_on(root, chord.type, chord.inversion),
                root,
                chord.type,
                chord.inversion,
                velocity
            );
        }

        // CHORD::GLOBAL as the chord type, or CHORD_GLOBAL_INVERSION as the inversion, means whatever the
        // conductor's chord has (as SCALE_GLOBAL does for the scale). Work out what that is now.
        static void resolve_global_chord(CHORD::Type &chord_number, int8_t &inversion) {
            harmony_setting_t setting;
            setting.chord.type = chord_number;
            setting.chord.inversion = inversion;
            const harmony_t harmony = setting.resolve(get_global_harmony());
            chord_number = harmony.chord.type;
            inversion = harmony.chord.inversion;
        }

        // Moves from the chord that's playing to a new one, leaving notes that are in both playing,
        // whatever retrigger_held_notes is.
        void change_chord_keeping_held_notes(int8_t pitch, CHORD::Type chord_number, int8_t inversion, uint8_t velocity) {
            resolve_global_chord(chord_number, inversion);
            this->change_notes(
                this->get_harmony().chord_on(pitch, chord_number, inversion),
                pitch,
                chord_number,
                inversion,
                velocity
            );
        }

        // Play a chord built on a pitch, which has to be in this player's key.
        void play_chord(int8_t pitch, CHORD::Type chord_number = CHORD::TRIAD, int8_t inversion = 0, uint8_t velocity = MIDI_MAX_VELOCITY) {
            resolve_global_chord(chord_number, inversion);
            if (debug) Serial_printf("\t--- play_chord: playing chord for %i (%s) - chord type %i, inversion %i\n", pitch, get_note_name_c(pitch), chord_number, inversion);
            this->play_notes(
                this->get_harmony().chord_on(pitch, chord_number, inversion),
                pitch,
                chord_number,
                inversion,
                velocity
            );
        }

        void stop_all() {
            this->trigger_off_for_pitch_because_changed(this->current_note);
        }

        virtual void trigger_off_for_pitch_because_length(int8_t pitch, uint8_t velocity = MIDI_MIN_VELOCITY) {
            // don't reset current_note so that we don't retrigger the same note again immediately
            if (is_playing_chord)
                this->stop_chord(this->current_chord_data);
            else {
                if (is_valid_note(this->current_note))
                    this->receive_note_off(channel, this->current_note, 0);
                if (is_valid_note(this->current_bass_note))
                    stop_bass_note();
                if (is_valid_note(this->current_topline_note))
                    stop_topline_note();
            }
            this->current_note = NOTE_OFF;
        }
        virtual void trigger_off_for_pitch_because_changed(int8_t pitch, uint8_t velocity = MIDI_MIN_VELOCITY) {
            if (is_playing_chord)
                this->stop_chord(this->current_chord_data);
            else {
                if (is_valid_note(this->current_note))
                    this->receive_note_off(channel, this->current_note, 0);
                if (is_valid_note(this->current_bass_note)) 
                    stop_bass_note();
                if (is_valid_note(this->current_topline_note))
                    stop_topline_note();
            }
            this->current_note = NOTE_OFF;
        }
        virtual void trigger_on_for_pitch(int8_t pitch, uint8_t velocity = MIDI_MAX_VELOCITY, CHORD::Type chord_number = CHORD::TRIAD, int8_t inversion = 0) {
            if (this->is_playing_chord || is_valid_note(this->current_note))
                this->trigger_off_for_pitch_because_changed(this->current_note);

            if (!is_valid_note(pitch))
                return;
            const bool will_play_chord = this->play_mode == play_mode_t::CHORDS && this->selected_chord_number != CHORD::NONE;
            if (will_play_chord) {
                // to a note that chords are built on, which might not be in the key
                pitch = snap_pitch(pitch, this->get_harmony().chord_scale_tones());
            } else if (this->play_mode != play_mode_t::NOTES) {
                pitch = snap_pitch(pitch, this->get_harmony().scale_tones());
            }
            this->current_note = pitch;


            #ifdef DEBUG_VELOCITY
                this->velocity = velocity;
            #endif
            if (!will_play_chord) {
                this->receive_note_on(channel, pitch, velocity);
                stop_bass_note();
                stop_topline_note();
            } else {
                this->play_chord(pitch, chord_number, inversion, velocity);
            }
        }

    private:
        play_mode_t play_mode = play_mode_t::NOTES;

        // what the chord is, for the displays and last_chord_data
        void set_current_chord(const chord_notes_t &notes, int8_t root, CHORD::Type chord_number, int8_t inversion, uint8_t velocity) {
            this->current_chord_data.clear();
            this->current_chord_data.set(chord_number, root, inversion, velocity);
            for (int i = 0 ; i < notes.count ; i++)
                this->current_chord_data.set_pitch(i, notes.notes[i]);
            this->current_chord = chord_number;
            this->is_playing_chord = true;
        }

        void play_notes(const chord_notes_t &notes, int8_t root, CHORD::Type chord_number, int8_t inversion, uint8_t velocity) {
            if (this->is_playing_chord && !this->retrigger_held_notes) {
                this->change_notes(notes, root, chord_number, inversion, velocity);
                return;
            }
            if (this->is_playing_chord)
                this->stop_chord(this->current_chord_data);

            this->set_current_chord(notes, root, chord_number, inversion, velocity);
            for (int8_t note : notes)
                receive_note_on(channel, note, velocity);
            play_bass_note(notes.bass(), velocity);
            play_topline_note(notes.topline(), velocity);
        }

        // All the note offs go before the note ons, for mono synths.
        void change_notes(const chord_notes_t &notes, int8_t root, CHORD::Type chord_number, int8_t inversion, uint8_t velocity) {
            const chord_instance_t old_chord = this->current_chord_data;
            const bool bass_changed = notes.bass() != this->current_bass_note;
            const bool topline_changed = notes.topline() != this->current_topline_note;

            for (int8_t note : old_chord.pitches)
                if (is_valid_note(note) && !notes.contains(note))
                    receive_note_off(channel, note, 0);
            if (bass_changed)
                stop_bass_note();
            if (topline_changed)
                stop_topline_note();

            for (int8_t note : notes)
                if (!chord_has_pitch(old_chord.pitches, note))
                    receive_note_on(channel, note, velocity);
            if (bass_changed)
                play_bass_note(notes.bass(), velocity);
            if (topline_changed)
                play_topline_note(notes.topline(), velocity);

            this->last_chord = this->current_chord;
            this->last_chord_data = old_chord;
            this->set_current_chord(notes, root, chord_number, inversion, velocity);
        }

        static bool chord_has_pitch(const int8_t pitches[PITCHES_PER_CHORD], int8_t note) {
            for (size_t i = 0 ; i < PITCHES_PER_CHORD ; i++)
                if (pitches[i] == note)
                    return true;
            return false;
        }

    public:
    #ifdef ENABLE_SCREEN
        // for caching available_values to save a bit of RAM
        #if __cplusplus >= 201703L
            inline static OptionList<LambdaSelectorControl<CHORD::Type>::option> *chord_type_control_options;
        #else
            static OptionList<LambdaSelectorControl<CHORD::Type>::option> *chord_type_control_options;
        #endif

        FLASHMEM
        // TODO: convert to MenuItemList*
        MenuItemList* make_menu_items(MenuItemList *menuitems = nullptr) {
            if (menuitems==nullptr)
                menuitems = new MenuItemList();

            #ifdef DEBUG_VELOCITY
                DirectNumberControl<int8_t> *velocity_control = new DirectNumberControl<int8_t>("Velocity", &this->velocity, 127, 0, 127);
                menuitems->add(velocity_control);
            #endif

            #ifdef CVINPUT_CONFIGURABLE_CHANNEL
                menuitems->add(new LambdaNumberControl<byte>("Channel", [=](byte v) -> void { this->set_channel(v); }, [=]() -> byte { return this->get_channel(); }));
            #endif

            //menuitems->add(new ToggleControl<bool>("Debug", &this->debug));

            // TODO: move scale/key and play mode items to a dedicated class that can be re-used
            // TODO: make mono, fake-poly, and true-poly versions of class:-
            //          mono forces one note at a time, and doesn't offer auto-chord function?
            //          fake-poly offers auto-chord functions
            //          true-poly doesn't offer auto-chord functions
            //          all versions offer quantisation to scale
            menuitems->add(new LambdaScaleMenuItemBar(
                "Scale / Key", 
                [=](scale_index_t scale) -> void { this->set_scale(scale); }, 
                [=]() -> scale_index_t { return this->get_scale(); },
                [=](int8_t scale_root) -> void { this->set_scale_root(scale_root); },
                [=]() -> int8_t { return this->get_scale_root(); },
                true
            ));

            SubMenuItemBar *bar = new SubMenuItemBar("Notes / chords");
            LambdaSelectorControl<int8_t> *play_mode_control = new LambdaSelectorControl<int8_t>(
                "Play",
                [=](int8_t v) -> void { this->set_play_mode(static_cast<play_mode_t>(v)); },
                [=]() -> int8_t { return static_cast<int8_t>(this->get_play_mode()); },
                nullptr,
                true
            );
            // the same list for every player
            static OptionList<LambdaSelectorControl<int8_t>::option> *play_mode_options = nullptr;
            if (play_mode_options == nullptr) {
                play_mode_control->add_available_value(static_cast<int8_t>(play_mode_t::NOTES), "Notes");
                play_mode_control->add_available_value(static_cast<int8_t>(play_mode_t::SCALE_NOTES), "Scale");
                play_mode_control->add_available_value(static_cast<int8_t>(play_mode_t::CHORDS), "Chords");
                play_mode_options = play_mode_control->get_available_values();
            } else {
                play_mode_control->set_available_values(play_mode_options);
            }
            bar->add(play_mode_control);

            LambdaSelectorControl<CHORD::Type> *selected_chord_control = new LambdaSelectorControl<CHORD::Type>(
                "Chord", 
                [=](CHORD::Type chord_type) -> void { this->set_selected_chord(chord_type); }, 
                [=]() -> CHORD::Type { return this->get_selected_chord(); },
                nullptr, true
            );
            if (chord_type_control_options==nullptr) {
                selected_chord_control->add_available_value(CHORD::GLOBAL, "Global");     // the conductor's chord type
                for (size_t i = 0 ; i < NUMBER_CHORDS ; i++) {
                    selected_chord_control->add_available_value(static_cast<CHORD::Type>(i), chords[i].label);
                }
                chord_type_control_options = selected_chord_control->get_available_values();
            } else {
                selected_chord_control->set_available_values(chord_type_control_options);
            }

            static override_label_t<int8_t> global_inversion_label = { "Global", CHORD_GLOBAL_INVERSION };
            bar->add(new LambdaNumberControl<int8_t>(
                "Inversion", 
                [=](int8_t v) -> void { this->set_inversion(v); }, 
                [=]() -> int8_t { return this->get_inversion(); },
                nullptr,
                CHORD_GLOBAL_INVERSION,     // the conductor's inversion
                MAX_INVERSIONS,
                true,
                false,
                &global_inversion_label
            ));
            bar->add(selected_chord_control);

            menuitems->add(bar);

            menuitems->add(new ChordMenuItem("Current chord",   &this->current_chord_data));
            menuitems->add(new ChordMenuItem("Last chord",      &this->last_chord_data));

            menuitems->add(new ToggleControl<bool>("Debug", &this->debug));

            return menuitems;
        }

    #endif

    #ifdef ENABLE_STORAGE
        virtual void setup_saveable_settings() override {
            ISaveableSettingHost::setup_saveable_settings();

            // The play mode is saved as the two settings that it used to be, so files work in older and newer
            // firmware. "quantise" comes first, and "play_chords" only counts when that's on.
            register_setting(new LSaveableSetting<bool>(
                    "quantise", 
                    "ChordPlayer",
                    nullptr,
                    [=](bool v) -> void {
                        if (!v)
                            this->set_play_mode(play_mode_t::NOTES);
                        else if (this->get_play_mode() == play_mode_t::NOTES)
                            this->set_play_mode(play_mode_t::SCALE_NOTES);
                    },
                    [=]() -> bool { return this->get_play_mode() != play_mode_t::NOTES; }
            ), SL_SCOPE_SCENE | SL_SCOPE_CLIP | SL_SCOPE_PROJECT);  // allow the play mode to be saved at scene or project level, since it's more of a performance setting than a preference setting

            register_setting(new LSaveableSetting<bool>(
                    "play_chords", 
                    "ChordPlayer",
                    nullptr,
                    [=](bool v) -> void {
                        if (this->get_play_mode() == play_mode_t::NOTES)
                            return;
                        if (v)
                            this->set_play_mode(play_mode_t::CHORDS);
                        else
                            this->set_play_mode(play_mode_t::SCALE_NOTES);
                    },
                    [=]() -> bool { return this->get_play_mode() == play_mode_t::CHORDS; }
            ), SL_SCOPE_SCENE | SL_SCOPE_CLIP | SL_SCOPE_PROJECT);

            register_setting(new LSaveableSetting<scale_index_t>(
                    "scale", 
                    "ChordPlayer",
                    &this->scale,
                    [=](scale_index_t v) -> void { this->set_scale(v); },
                    [=]() -> scale_index_t { return this->get_scale(); }
            ), SL_SCOPE_SCENE | SL_SCOPE_CLIP | SL_SCOPE_PROJECT);  // allow scale to be saved at scene or project level, since it's more of a performance setting than a preference setting

            register_setting(new LSaveableSetting<int8_t>(
                    "scale_root", 
                    "ChordPlayer",
                    &this->scale_root,
                    [=](int8_t v) -> void { this->set_scale_root(v); },
                    [=]() -> int8_t { return this->get_scale_root(); }
            ), SL_SCOPE_SCENE | SL_SCOPE_CLIP | SL_SCOPE_PROJECT);  // allow scale_root to be saved at scene or project level, since it's more of a performance setting than a preference setting

            register_setting(new LSaveableSetting<int8_t>(
                    "inversion", 
                    "ChordPlayer",
                    &this->inversion,
                    [=](int8_t v) -> void { this->set_inversion(v); },
                    [=]() -> int8_t { return this->get_inversion(); } 
            ), SL_SCOPE_SCENE | SL_SCOPE_CLIP | SL_SCOPE_PROJECT);  // allow inversion to be saved at scene or project level, since it's more of a performance setting than a preference setting

            register_setting(new LSaveableSetting<int>(
                    "selected_chord_number", 
                    "ChordPlayer",
                    nullptr,
                    [=](int v) -> void { this->set_selected_chord((CHORD::Type)v); },
                    [=]() -> int { return (int)this->get_selected_chord(); }
            ), SL_SCOPE_SCENE | SL_SCOPE_CLIP | SL_SCOPE_PROJECT);  // allow selected_chord_number to be saved at scene or project level, since it's more of a performance setting than a preference setting

            #ifdef CVINPUT_CONFIGURABLE_CHANNEL
                register_setting(new LSaveableSetting<uint8_t>(
                        "channel", 
                        "ChordPlayer",
                        &this->channel,
                        [=](uint8_t v) -> void { this->set_channel(v); },
                        [=]() -> uint8_t { return this->get_channel(); }
                ), SL_SCOPE_SCENE | SL_SCOPE_PROJECT);  // allow channel to be saved at scene or project level, since it's more of a performance setting than a preference setting
            #endif
        }

    #endif

};

#endif