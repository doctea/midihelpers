#if defined(USE_TINYUSB) && (defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350))

#if !defined(USB_MIDI_VID) || !defined(USB_MIDI_PID) || !defined(USB_MIDI_MANUFACTURER) || !defined(USB_MIDI_PRODUCT)
	#error "USB_TINYUSB and ARDUINO_ARCH_RP2040 defined, but missing one or more of USB_MIDI_VID, USB_MIDI_PID, USB_MIDI_MANUFACTURER or USB_MIDI_PRODUCT"
#endif

//#include "Config.h"
#include "midi_usb/midi_usb_rp2040.h"

//#include "debug.h"

// midihelpers library clock handling
#include <clock.h>
#include <bpm.h>

#ifdef USE_TINYUSB
    Adafruit_USBD_MIDI usb_midi;
    MIDI_CREATE_INSTANCE(Adafruit_USBD_MIDI, usb_midi, USBMIDI);
#endif

#ifdef USE_DINMIDI
    extern RP2040OutputWrapperClass *output_wrapper;

    #ifdef MIDI_SERIAL_SOFTWARE
        #include <SoftwareSerial.h>
        SoftwareSerial SoftSerial(MIDI_SERIAL_OUT_PIN, -1, false);
        MIDI_CREATE_INSTANCE(SoftwareSerial, SoftSerial, DINMIDI);
    #endif
    #ifdef MIDI_SERIAL_SPIO
        SerialPIO spio(MIDI_SERIAL_OUT_PIN, NOPIN); // was SerialPIO::NOPIN for other versions of the framework?
        MIDI_CREATE_INSTANCE(SerialPIO, spio, DINMIDI);
    #endif
    #ifdef MIDI_SERIAL_HARDWARE
        MIDI_CREATE_INSTANCE(HardwareSerial, Serial1, DINMIDI);
    #endif

    void set_din_midi_clock_output_divider(uint32_t v) {
        output_wrapper->set_din_midi_clock_output_divider(v);
    }
    uint32_t get_din_midi_clock_output_divider() {
        return output_wrapper->get_din_midi_clock_output_divider();
    } 
#endif

uint32_t external_cv_ticks_per_pulse_values[] = { 1, 2, 3, 4, 6, 8, 12, 16, 24 };
#define NUM_EXTERNAL_CV_TICKS_VALUES (sizeof(external_cv_ticks_per_pulse_values)/sizeof(uint32_t))
#ifdef ENABLE_CLOCK_INPUT_CV
    void set_external_cv_ticks_per_pulse_values(uint32_t new_value) {
        external_cv_ticks_per_pulse = new_value;
        //reset_clock();
        ticks = 0;
    }
    uint32_t get_external_cv_ticks_per_pulse_values() {
        return external_cv_ticks_per_pulse;
    }
#endif

#ifdef USE_TINYUSB
void setup_usb() {
    #if defined(ARDUINO_ARCH_MBED) && (defined(ARDUINO_ARCH_RP2040) || defined(ARDUINO_ARCH_RP2350))
        // Manual begin() is required on core without built-in support for TinyUSB such as mbed rp2040
        TinyUSB_Device_Init(0);
    #endif

    USBDevice.setID(USB_MIDI_VID, USB_MIDI_PID);
    USBDevice.setManufacturerDescriptor(USB_MIDI_MANUFACTURER); //"TyrellCorp");
    USBDevice.setProductDescriptor(USB_MIDI_PRODUCT); //"Microlidian");

    //while( !TinyUSBDevice.mounted() ) delay(1);
}
#endif

void messages_log_add(String);

void auto_handle_start() {
    //if (Serial) Serial.println("auto_handle_start()"); Serial.flush();
    #if defined(ENABLE_SCREEN) && __has_include("menu_messages.h")
        messages_log_add("auto_handle_start()!");
    #endif

    if(clock_mode != CLOCK_EXTERNAL_USB_HOST) {
        // automatically switch to using external USB clock if we receive a START message from the usb host
        change_clock_mode(CLOCK_EXTERNAL_USB_HOST);
        //ticks = 0;
        //messages_log_add(String("Auto-switched to CLOCK_EXTERNAL_USB_HOST"));
    }
    pc_usb_midi_handle_start();
}

void auto_handle_start_wrapper();

void setup_midi() {
    // setup USB MIDI connection
    #ifdef USE_TINYUSB
        USBMIDI.begin(MIDI_CHANNEL_OMNI);
        USBMIDI.turnThruOff();

        // callbacks for messages received from USB MIDI host
        USBMIDI.setHandleClock(pc_usb_midi_handle_clock);
        USBMIDI.setHandleStart(pc_usb_midi_handle_start);
        //USBMIDI.setHandleStart(auto_handle_start_wrapper);
        USBMIDI.setHandleStop(pc_usb_midi_handle_stop);
        USBMIDI.setHandleContinue(pc_usb_midi_handle_continue);
    #endif

    #ifdef USE_DINMIDI
        // setup serial MIDI output on standard UART pins; send only
        DINMIDI.begin(0);
        DINMIDI.turnThruOff();
    #endif
}


#ifdef ENABLE_SCREEN
    #include "menuitems_lambda.h"
    #include "menuitems_lambda_selector.h"
    #include "menuitems_selector.h"
    #include "submenuitem_bar.h"
    #if __has_include("mymenu_items/ParameterMenuItems_lowmemory.h")
        // not used below, but kept for projects that relied on it coming in from here
        #include "mymenu_items/ParameterMenuItems_lowmemory.h"
    #endif

    #ifdef ENABLE_BUTTON_MATRIX
        #include "include_keypad.h"
    #endif

    // #ifdef ENABLE_STORAGE
    //     #include "storage/storage.h"
    // #endif

    extern uint32_t external_cv_ticks_per_pulse_values[9];
    #define NUM_EXTERNAL_CV_TICKS_VALUES (sizeof(external_cv_ticks_per_pulse_values)/sizeof(uint32_t))

    void RP2040DualMIDIOutputWrapper::create_menu_items() {
        // controls for cv-to-midi outputs..

        menu->add_page("System settings", C_WHITE, true, "Settings");

        // TODO: make a mechanism to be able to do something like this here
        // #ifdef ENABLE_STORAGE
        //     DualMenuItem *system_settings_bar = new DualMenuItem("System settings");
        //     system_settings_bar->add(new ActionConfirmItem("Load", &load_system_settings, false));
        //     system_settings_bar->add(new ActionConfirmItem("Save", &save_system_settings, false));
        //     menu->add(system_settings_bar);
        // #endif

        #ifdef ENABLE_BUTTON_MATRIX
            // TODO: probably want to move this somewhere else, as it's not really
            // specific to the MIDI output wrapper; maybe should be in the main menu setup or something?
            SubMenuItemBar *settings_bar = new SubMenuItemBar("Hardware settings");
            settings_bar->add(new LambdaToggleControl(
                "Keypad Enabled", 
                [=](bool v) -> void { 
                    menu->set_keypad_enabled(v);
                    if (v) {
                        setup_keypad();
                    }
                },
                [=]() -> bool { return menu->is_keypad_enabled(); }
            ));
            menu->add(settings_bar);
        #endif

        // global MIDI settings
        SubMenuItemBar *midi_settings_bar = new SubMenuItemBar("MIDI settings");
        
        LambdaSelectorControl<OUTPUT_TYPE> *output_mode_selector = new LambdaSelectorControl<OUTPUT_TYPE>(
            "DIN output mode", 
            [=](OUTPUT_TYPE a) -> void { this->set_output_mode(a); },
            [=]() -> OUTPUT_TYPE { return this->get_output_mode(); },
            nullptr, 
            true
        );
        for (int i = 0 ; i < sizeof(available_output_types)/sizeof(output_type_t) ; i++) {
            output_mode_selector->add_available_value(available_output_types[i].type_id, available_output_types[i].label);
        }
        midi_settings_bar->add(output_mode_selector);

        LambdaToggleControl *cc_output_toggle = new LambdaToggleControl(
            "CC Output", 
            [=](bool v) -> void { this->set_cc_output_enabled(v); },
            [=]() -> bool { return this->is_cc_output_enabled(); }
        );
        midi_settings_bar->add(cc_output_toggle);

        menu->add(midi_settings_bar);

        #ifdef ENABLE_CLOCK_INPUT_CV
            SelectorControl<uint32_t> *external_cv_ticks_per_pulse_selector = new SelectorControl<uint32_t>("External CV clock: Pulses per tick");
            external_cv_ticks_per_pulse_selector->available_values = external_cv_ticks_per_pulse_values;
            external_cv_ticks_per_pulse_selector->num_values = NUM_EXTERNAL_CV_TICKS_VALUES;
            external_cv_ticks_per_pulse_selector->f_setter = set_external_cv_ticks_per_pulse_values;
            external_cv_ticks_per_pulse_selector->f_getter = get_external_cv_ticks_per_pulse_values;
            menu->add(external_cv_ticks_per_pulse_selector);
        #endif

        // todo: make this a 'horizontal selector' like the SelectorControl above; maybe make a LambdaSelectorControl...
        // todo: actually, maybe make SelectorControl capable of accepting callback lambdas so that we don't need to waste memory on a LinkedList implementation
        /*LambdaSelectorControl<uint32_t> *din_midi_clock_output_divider = new LambdaSelectorControl<uint32_t>(
            "DIN MIDI: send clock every X pulses", 
            [=](uint32_t v) -> void { set_din_midi_clock_output_divider(v); },
            [=](void) -> uint32_t { return this->get_din_midi_clock_output_divider(); },
            nullptr,
            true,
            true
        );
        for (int i = 0 ; i < NUM_EXTERNAL_CV_TICKS_VALUES ; i++) {
            din_midi_clock_output_divider->add_available_value(
                external_cv_ticks_per_pulse_values[i], 
                (new String(external_cv_ticks_per_pulse_values[i]))->c_str()
            );
        }*/
        #ifdef USE_DINMIDI
            SelectorControl<uint32_t> *din_midi_clock_output_divider = new SelectorControl<uint32_t>("DIN MIDI: clock divider");
            din_midi_clock_output_divider->available_values = external_cv_ticks_per_pulse_values;
            din_midi_clock_output_divider->num_values = NUM_EXTERNAL_CV_TICKS_VALUES;
            din_midi_clock_output_divider->f_setter = ::set_din_midi_clock_output_divider;
            din_midi_clock_output_divider->f_getter = ::get_din_midi_clock_output_divider;
            menu->add(din_midi_clock_output_divider);
        #endif
    }
#endif

#endif
