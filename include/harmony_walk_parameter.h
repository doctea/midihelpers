#pragma once

#ifdef ENABLE_SCALES

#include "conductor.h"
#include "parameters/Parameter.h"

template<typename DataType>
class ConductorHarmonyParameter : public LDataParameter<DataType> {
    Conductor *target;
    vl::Func<DataType(void)> getter;
    vl::Func<void(DataType)> setter;
    vl::Func<const char *(DataType)> formatter;
    DataType observed_value;
    bool applying_output = false;

    void apply_output(DataType value) {
        observed_value = value;
        applying_output = true;
        setter(value);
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
            if (!applying_output) {
                this->setInitialValueFromData(value);
                this->initial_output_pending = true;
            }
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

class ConductorChordTypeParameter : public ConductorHarmonyParameter<int16_t> {
public:
    explicit ConductorChordTypeParameter(Conductor *conductor)
        : ConductorHarmonyParameter<int16_t>(
              conductor,
              "Chord Type",
              [conductor]() -> int16_t { return (int16_t)conductor->get_chord_type(); },
              [conductor](int16_t value) { conductor->set_chord_type((CHORD::Type)value); },
              0,
              NUMBER_CHORDS - 1,
              [](int16_t value) -> const char * {
                  return value >= 0 && value < (int16_t)NUMBER_CHORDS ? chords[value].label : "--";
              }
          ) {}
};

// Moves the current chord's degree or inversion up or down from wherever it is, so it follows the chords
// as they change. 0 leaves the chord alone. Can be modulated, or set by hand as a fixed offset.
class ConductorChordOffsetParameter : public LDataParameter<int16_t> {
    static const char *format_offset(int16_t value) {
        static char text[8];
        snprintf(text, sizeof(text), value == 0 ? "%d" : "%+d", (int)value);
        return text;
    }

public:
    ConductorChordOffsetParameter(
        const char *label,
        vl::Func<void(int16_t)> setter_func,
        int16_t largest_offset
    )
        : LDataParameter<int16_t>(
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
