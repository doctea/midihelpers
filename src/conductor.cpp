// conductor.cpp
// Provides the global Conductor singleton.
// Include this in exactly one translation unit per project.
#include "conductor.h"

#if defined(ENABLE_PARAMETERS) && defined(ENABLE_SCALES)
    #include "harmony_walk_parameter.h"
    #include "parameter_list.h"
#endif

Conductor *conductor = nullptr;  // defined here, declared extern in conductor.h

#if defined(ENABLE_PARAMETERS) && defined(ENABLE_SCALES)
Conductor::Conductor() {
    #ifdef ENABLE_STORAGE
        this->set_path_segment("Conductor");
    #endif
    #ifdef ENABLE_SCALES
        set_global_scale_identity_target(&this->global_scale_identity);
        set_global_chord_identity_target(&this->global_chord_identity);
    #endif
    harmony_parameters = new ParameterList();
    harmony_parameters->add(new HarmonyWalkParameter(this));
    harmony_parameters->add(new ConductorRootNoteParameter(this));
    harmony_parameters->add(new ConductorModeParameter(this));
    harmony_parameters->add(new ConductorChordTypeParameter(this));
    harmony_parameters->add(new ConductorChordDegreeParameter(this));
    harmony_parameters->add(new ConductorChordInversionParameter(this));
}
#endif

#if defined(ENABLE_PARAMETERS) && defined(ENABLE_SCALES)
ParameterList *Conductor::get_parameters() {
    return harmony_parameters;
}

#if defined(ENABLE_STORAGE)
void Conductor::register_harmony_parameters_as_children() {
    if (harmony_parameters == nullptr) return;
    for (FloatParameter *parameter : *harmony_parameters)
        register_child(parameter);
}
#endif
#endif

// Defines Conductor::create_menu_items().
// Kept in a separate translation unit so that the menu headers (which have
// ordering dependencies) are never pulled into conductor.h.

#ifdef ENABLE_SCREEN

// Menu prerequisites — order matters
#include "menu.h"
#include "submenuitem.h"
#include "submenuitem_bar.h"
#include "menuitems_action.h"
#include "mymenu/menu_bpm.h"
#include "mymenu/menu_clock_source.h"
#ifdef ENABLE_SCALES
    #include "mymenu/menuitems_scale.h"
    #include "mymenu/menuitems_harmony.h"
#endif
#if defined(ENABLE_PARAMETERS) && defined(ENABLE_SCALES)
    #include "mymenu_items/ParameterMenuItems_lowmemory.h"
#endif

// Now include the conductor types (all menu types already defined above)
#include "mymenu/menu_conductor.h"  // ConductorTransportBar + conductor extern

void Conductor::make_menu_items(Menu *menu, conductor_menu_options_t options) {
    // BPM + song position display
    menu->add(new BPMPositionIndicator());
    // Clock source selector
    menu->add(new ClockSourceSelectorControl("Clock source", clock_mode));
    // Transport controls (Start / Stop / Continue / Restart)
    menu->add(new ConductorTransportBar());

    #if defined(ENABLE_TIME_SIGNATURE) || defined(ENABLE_SCALES)
        if (!(options & COMBINE_TIME_SIG_WITH_TRANSPORT) && (options & COMBINE_HARMONY_WITH_TIME_SIG))
            // combine time signature and harmony settings into a single "Muse" page
            menu->add_page("Muse", C_WHITE, false, "Conductor");
        else if (!(options & COMBINE_TIME_SIG_WITH_TRANSPORT))
            // separate time signature page
            menu->add_page("Time signature", C_WHITE, false, "Conductor");

        #ifdef ENABLE_TIME_SIGNATURE
            menu->add(new TimeSignatureIndicator());
        #endif

        menu->remember_opened_page(-1, true);

        if (!(options & COMBINE_HARMONY_WITH_TIME_SIG)) {
            menu->add_page("Harmony", C_WHITE, true, "Conductor");
            menu->remember_opened_page(-1, true);
        }

        #ifdef ENABLE_SCALES
            LambdaScaleMenuItemBar *global_quantise_bar = new LambdaScaleMenuItemBar(
                "Global Scale",
                [](scale_index_t t)   { conductor->set_scale_type(t); },
                []() -> scale_index_t { return conductor->get_scale_type(); },
                [](int8_t r)          { conductor->set_scale_root(r); },
                []() -> int8_t        { return conductor->get_scale_root(); }
            );
            LambdaQuantiseModeControl *quant_mode = new LambdaQuantiseModeControl(
                "Quantise",
                [=](int8_t v) -> void {
                    this->set_global_quantise_mode((quantise_mode_t)constrain((int)v, (int)quantise_mode_t::QUANTISE_MODE_NONE, (int)quantise_mode_t::QUANTISE_MODE_CHORD));
                },
                [=]() -> int8_t {
                    return (int8_t)this->get_global_quantise_mode();
                }
            );
            global_quantise_bar->add(quant_mode);

            menu->add(global_quantise_bar);

            LambdaChordSubMenuItemBar *global_chord_bar = new LambdaChordSubMenuItemBar(
                "Global Chord", 
                [=](int8_t degree) -> void { conductor->set_chord_degree(degree); },
                [=]() -> int8_t { return conductor->get_chord_degree(); },
                [=](CHORD::Type chord_type) -> void { conductor->set_chord_type(chord_type); }, 
                [=]() -> CHORD::Type { return conductor->get_chord_type(); },
                [=](int8_t inversion) -> void { conductor->set_chord_inversion(inversion); },
                [=]() -> int8_t { return conductor->get_chord_inversion(); },
                false, true, true
            );
            global_chord_bar->add_borrowed_control(
                [=](scale_index_t scale) -> void { conductor->set_chord_borrowed_scale(scale); },
                [=]() -> scale_index_t { return conductor->get_chord_borrowed_scale(); }
            );
            // global_chord_bar->add(new LambdaToggleControl("Quantise",
            //     [=](bool v) -> void { conductor->set_global_quantise_chord_on(v); },
            //     [=]() -> bool { return conductor->is_global_quantise_chord_on(); }
            // ));
            menu->add(global_chord_bar);

            menu->add(new HarmonyDisplay(
                "Scale", 
                get_global_scale_identity(),
                nullptr,
                &conductor->global_quantise_mode,
                &conductor->global_chord_identity
            ));
            
            menu->add(new HarmonyWalkControl(
                "Harmony walk",
                [](int index) {
                    int8_t root;
                    scale_index_t scale;
                    if (harmony_walk_get(index, root, scale))
                        conductor->set_scale_identity(root, scale);
                },
                []() -> int { return harmony_walk_find_index(conductor->get_scale_root(), conductor->get_scale_type()); }
            ));

            #if defined(ENABLE_PARAMETERS)
                if (harmony_parameters != nullptr)
                    create_low_memory_parameter_controls("Harmony Parameters", harmony_parameters);
            #endif

        #endif
    #endif
}

#endif // ENABLE_SCREEN
