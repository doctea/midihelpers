#pragma once

#ifdef ENABLE_SCALES

#include "conductor.h"
#include "parameters/Parameter.h"

// Set while a Harmony parameter that's being modulated sends its value to the conductor. The other
// Harmony parameters don't take that value as their base: if they're modulated too, they'd send it
// back with their own modulation added, the first would take that as its base, and so on round
// (the key drifting to the end of its range, and the result depending on which knob moved first).
inline bool &harmony_parameter_sending_modulated_value() {
    static bool sending = false;
    return sending;
}

template<typename DataType>
class ConductorHarmonyParameter : public LDataParameter<DataType> {
    Conductor *target;
    vl::Func<DataType(void)> getter;
    vl::Func<void(DataType)> setter;
    vl::Func<const char *(DataType)> formatter;
    DataType observed_value;
    bool applying_output = false;

    // modulation connected (even if it's at 0 for now)
    bool is_modulated() {
        return this->has_active_modulation();
    }

    void apply_output(DataType value) {
        observed_value = value;
        applying_output = true;
        bool &sending_modulated = harmony_parameter_sending_modulated_value();
        const bool was_sending_modulated = sending_modulated;
        if (is_modulated())
            sending_modulated = true;
        setter(value);
        sending_modulated = was_sending_modulated;
        applying_output = false;
    }

public:
    ConductorHarmonyParameter(
        Conductor *conductor,
        const char *label,
        vl::Func<DataType(void)> getter_func,
        vl::Func<void(DataType)> setter_func,
        DataType minimum,
        DataType maximum,
        vl::Func<const char *(DataType)> formatter_func
    )
        : LDataParameter<DataType>(
              label,
              [this](DataType value) { apply_output(value); },
              [getter_func]() -> DataType { return getter_func(); },
              minimum, maximum),
          target(conductor), getter(getter_func), setter(setter_func), formatter(formatter_func), observed_value(getter_func()) {
        this->setInitialValueFromData(observed_value);
        target->register_harmony_change_callback([this](const scale_identity_t &scale, const chord_identity_t &) {
            (void)scale;
            const DataType value = getter();
            if (value == observed_value) return;
            observed_value = value;
            if (applying_output)
                return;
            // another modulated Harmony parameter moved it: following would feed back (see above)
            if (
                harmony_parameter_sending_modulated_value()
                && is_modulated()
            )
                return;
            this->setInitialValueFromData(value);
            this->initial_output_pending = true;
        });
    }

    const char *getFormattedValue() override { return formatter(this->getCurrentDataValue()); }
    const char *getFormattedValue(float normal) override { return formatter(this->normalToData(normal)); }
    const char *getFormattedLimit(float value) override { return formatter((DataType)value); }

#ifdef ENABLE_STORAGE
    void setup_saveable_settings() override {
        FloatParameter::setup_saveable_settings();
        this->register_setting(new LSaveableSetting<int16_t>(
            "range_minimum", "Range", &this->minimumDataRange,
            [this](int16_t value) { this->setRangeMinimumLimit(value); },
            [this]() -> int16_t { return this->getRangeMinimumLimit(); }
        ), SL_SCOPE_SCENE, false);
        this->register_setting(new LSaveableSetting<int16_t>(
            "range_maximum", "Range", &this->maximumDataRange,
            [this](int16_t value) { this->setRangeMaximumLimit(value); },
            [this]() -> int16_t { return this->getRangeMaximumLimit(); }
        ), SL_SCOPE_SCENE, false);
        // The value set by hand, without modulation. The Conductor saves its key and scale with any
        // modulation added; loading those makes them this parameter's base, so the modulation would
        // be added twice. This loads after the Conductor's own settings (it's a child) and puts the
        // base back. Saved with the same scope as the Conductor's key and scale.
        this->register_setting(new LSaveableSetting<DataType>(
            "base", "Harmony", nullptr,
            [this](DataType value) { this->updateValueFromData(value); },
            [this]() -> DataType { return this->getCurrentDataValue(); }
        ), SL_SCOPE_PROJECT, false);
    }
#endif
};

class HarmonyWalkParameter : public ConductorHarmonyParameter<int16_t> {
public:
    explicit HarmonyWalkParameter(Conductor *conductor, const char *label = "Harmony walk")
        : ConductorHarmonyParameter<int16_t>(
              conductor,
              label,
              [conductor]() -> int16_t { return (int16_t)harmony_walk_find_index(conductor->get_scale_root(), conductor->get_scale_type()); },
              [conductor](int16_t value) {
                  int8_t root;
                  scale_index_t scale;
                  if (harmony_walk_get(value, root, scale)) conductor->set_scale_identity(root, scale);
              },
              0,
              HARMONY_WALK_LENGTH - 1,
              [](int16_t value) -> const char * { return harmony_walk_get_label(value); }
          ) {}
};

class ConductorRootNoteParameter : public ConductorHarmonyParameter<int16_t> {
public:
    explicit ConductorRootNoteParameter(Conductor *conductor)
        : ConductorHarmonyParameter<int16_t>(
              conductor,
              "Root Note",
              [conductor]() -> int16_t { return conductor->get_scale_root(); },
              [conductor](int16_t value) { conductor->set_scale_root((int8_t)value); },
              0,
              11,
              [](int16_t value) -> const char * { return get_note_name_c((int8_t)value); }
          ) {}
};

class ConductorModeParameter : public ConductorHarmonyParameter<int16_t> {
    static int16_t selector_position(scale_index_t scale) {
        for (size_t position = 0; position < NUMBER_SCALES; ++position)
            if (get_scale_for_selector_position(position) == scale) return (int16_t)position;
        return 0;
    }

public:
    explicit ConductorModeParameter(Conductor *conductor)
        : ConductorHarmonyParameter<int16_t>(
              conductor,
              "Mode",
              [conductor]() -> int16_t { return selector_position(conductor->get_scale_type()); },
              [conductor](int16_t position) { conductor->set_scale_type(get_scale_for_selector_position((size_t)position)); },
              0,
              (int16_t)NUMBER_SCALES - 1,
              [](int16_t position) -> const char * { return scales[get_scale_for_selector_position((size_t)position)]->label; }
          ) {}
};

// What the conductor's chord parameters share: a range that's saved with the scene.
class ConductorChordParameterBase : public LDataParameter<int16_t> {
public:
    ConductorChordParameterBase(
        const char *label,
        vl::Func<void(int16_t)> setter_func,
        vl::Func<int16_t(void)> getter_func,
        int16_t minimum,
        int16_t maximum
    )
        : LDataParameter<int16_t>(
              label,
              setter_func,
              getter_func,
              minimum,
              maximum
          ) {}

    float dataToNormal(int16_t value) override {
        // a range with only one value in it would divide by zero
        if (this->get_effective_minimum_data_value() == this->get_effective_maximum_data_value())
            return 0.0f;
        return LDataParameter<int16_t>::dataToNormal(value);
    }

#ifdef ENABLE_STORAGE
    void setup_saveable_settings() override {
        FloatParameter::setup_saveable_settings();
        this->register_setting(new LSaveableSetting<int16_t>(
            "range_minimum", "Range", &this->minimumDataRange,
            [this](int16_t value) { this->setRangeMinimumLimit(value); },
            [this]() -> int16_t { return this->getRangeMinimumLimit(); }
        ), SL_SCOPE_SCENE, false);
        this->register_setting(new LSaveableSetting<int16_t>(
            "range_maximum", "Range", &this->maximumDataRange,
            [this](int16_t value) { this->setRangeMaximumLimit(value); },
            [this]() -> int16_t { return this->getRangeMaximumLimit(); }
        ), SL_SCOPE_SCENE, false);
    }
#endif
};

// Chord Type shows and sets the current chord's type, like the Global Chord menu. Modulation moves the
// type up or down from there, within the range, without changing the chord itself. So a new chord
// arrives already modulated, and the modulated type is never saved.
class ConductorChordTypeParameter : public ConductorChordParameterBase {
    Conductor *conductor;

    static const char *format_type(int16_t type) {
        if (
            type < 0
            || type >= (int16_t)NUMBER_CHORDS
        )
            return "--";
        return chords[type].label;
    }

public:
    explicit ConductorChordTypeParameter(Conductor *conductor)
        : ConductorChordParameterBase(
              "Chord Type",
              [conductor](int16_t type) { conductor->set_chord_type((CHORD::Type)type); },
              [conductor]() -> int16_t { return (int16_t)conductor->get_chord_type(); },
              0,
              NUMBER_CHORDS - 1
          ),
          conductor(conductor) {
        this->setInitialValueFromData(conductor->get_chord_type());
        // follow the chord's type when something else changes it
        conductor->register_harmony_change_callback([this](const scale_identity_t &, const chord_identity_t &) {
            const int16_t type = this->conductor->get_chord_type();
            if (type != this->getCurrentDataValue())
                this->setInitialValueFromData(type);
        });
    }

    const char *getFormattedValue() override { return format_type(this->getCurrentDataValue()); }
    const char *getFormattedValue(float normal) override { return format_type(this->normalToData(normal)); }
    const char *getFormattedLimit(float value) override { return format_type((int16_t)value); }

    // Called for a change by hand and for modulation. The modulation goes to the conductor as a number of
    // steps, so it doesn't depend on which chord is playing.
    void sendCurrentTargetValue() override {
        const int16_t type = this->getCurrentDataValue();
        if (
            type != this->conductor->get_chord_type()
            && type >= 0
            && type < (int16_t)NUMBER_CHORDS
        )
            this->conductor->set_chord_type((CHORD::Type)type);

        // for the display of where modulation has taken it
        const float position = this->constrainNormal(this->getCurrentNormalValue() + this->modulateNormalValue);
        this->lastModulatedNormalValue = position;
        this->lastOutputNormalValue = position;
        this->lastRealOutputNormalValue = position;
        this->initial_output_pending = false;

        const int16_t lowest = this->get_effective_minimum_data_value();
        const int16_t highest = this->get_effective_maximum_data_value();
        const int steps = (int)roundf(this->modulateNormalValue * (float)(highest - lowest));
        this->conductor->set_chord_type_modulation(steps, lowest, highest);
    }

    // the range moved: send the modulation again, with the new range
    void setRangeMinimumLimit(float value) override {
        ConductorChordParameterBase::setRangeMinimumLimit(value);
        this->setInitialValueFromData(this->getCurrentDataValue());
        this->initial_output_pending = true;
    }
    void setRangeMaximumLimit(float value) override {
        ConductorChordParameterBase::setRangeMaximumLimit(value);
        this->setInitialValueFromData(this->getCurrentDataValue());
        this->initial_output_pending = true;
    }
};

// Moves the current chord's degree or inversion up or down from wherever it is, so it follows the chords
// as they change. 0 leaves the chord alone. Can be modulated, or set by hand as a fixed offset.
class ConductorChordOffsetParameter : public ConductorChordParameterBase {
    static const char *format_offset(int16_t value) {
        static char text[8];
        snprintf(text, sizeof(text), value == 0 ? "%d" : "%+d", (int)value);
        return text;
    }

    // Values are stored as a position within the range, so without this, changing the range would move
    // the hand-set offset (eg 0 would become +3 when the range changes from -6..+6 to 0..+6).
    void keep_offset_in_new_range(int16_t offset) {
        this->setInitialValueFromData(this->constrainDataToRange(offset));
        this->initial_output_pending = true;
    }

public:
    ConductorChordOffsetParameter(
        const char *label,
        vl::Func<void(int16_t)> setter_func,
        int16_t largest_offset
    )
        : ConductorChordParameterBase(
              label,
              setter_func,
              []() -> int16_t { return 0; },
              -largest_offset,
              largest_offset
          ) {
        this->setInitialValueFromData(0);
    }

    const char *getFormattedValue() override { return format_offset(this->getCurrentDataValue()); }
    const char *getFormattedValue(float normal) override { return format_offset(this->normalToData(normal)); }
    const char *getFormattedLimit(float value) override { return format_offset((int16_t)value); }

    void setRangeMinimumLimit(float value) override {
        const int16_t offset = this->getCurrentDataValue();
        ConductorChordParameterBase::setRangeMinimumLimit(value);
        keep_offset_in_new_range(offset);
    }
    void setRangeMaximumLimit(float value) override {
        const int16_t offset = this->getCurrentDataValue();
        ConductorChordParameterBase::setRangeMaximumLimit(value);
        keep_offset_in_new_range(offset);
    }

#ifdef ENABLE_STORAGE
    void setup_saveable_settings() override {
        ConductorChordParameterBase::setup_saveable_settings();
        // the offset set by hand, without any modulation
        this->register_setting(new LSaveableSetting<int16_t>(
            "offset", "Chord", nullptr,
            [this](int16_t value) { this->updateValueFromData(value); },
            [this]() -> int16_t { return this->getCurrentDataValue(); }
        ), SL_SCOPE_SCENE, false);
    }
#endif
};

class ConductorChordDegreeParameter : public ConductorChordOffsetParameter {
public:
    explicit ConductorChordDegreeParameter(Conductor *conductor)
        : ConductorChordOffsetParameter(
              "Chord Degree",
              [conductor](int16_t offset) { conductor->set_chord_degree_offset((int8_t)offset); },
              PITCHES_PER_SCALE - 1
          ) {}
};

class ConductorChordInversionParameter : public ConductorChordOffsetParameter {
public:
    explicit ConductorChordInversionParameter(Conductor *conductor)
        : ConductorChordOffsetParameter(
              "Chord Inversion",
              [conductor](int16_t offset) { conductor->set_chord_inversion_offset((int8_t)offset); },
              MAX_INVERSIONS
          ) {}
};

#endif
