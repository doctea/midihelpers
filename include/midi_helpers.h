#if (defined __GNUC__) && (__GNUC__ >= 5) && (__GNUC_MINOR__ >= 4) && (__GNUC_PATCHLEVEL__ > 1)
  #pragma GCC diagnostic ignored "-Wformat-truncation"
  #pragma GCC diagnostic ignored "-Wstringop-truncation"
#endif

#pragma once

#ifdef ARDUINO
  #include <Arduino.h>
#else
  #include <cinttypes>
  #include <string.h>
#endif

#define NOTE_OFF -1

#define MIDI_MAX_VELOCITY 127
#define MIDI_MIN_VELOCITY 0
#define MIDI_MAX_CC       127
#define MIDI_MIN_CC       0
#define MIDI_MAX_NOTE     127
#define MIDI_MIN_NOTE     0
#define MIDI_NUM_NOTES	  128

#define MIDI_MAX_CHANNEL 16
#define MIDI_MIN_CHANNEL 1
#define MIDI_CHANNEL_OMNI 0


#ifdef ARDUINO
String get_note_name(int pitch);
#endif
// Returns a pointer to shared static buffers: not safe to call from two cores at once.
const char *get_note_name_c(int pitch, int channel = 1, bool include_octave = true);
// Same text, written to the caller's buffer, so it is safe from any core. Returns the buffer.
const char *format_note_name(char *buffer, size_t buffer_size, int pitch, int channel = 1, bool include_octave = true);
#define NOTE_NAME_LENGTH 4  // 3 characters + \0 terminator. eg "C#5\0", "D3\0"
extern const char *note_names[];
bool is_valid_note(int8_t byte);

// for doing lowest_note and highest_note
enum NOTE_LIMIT_MODE : int8_t {
    IGNORE, TRANSPOSE
};
inline NOTE_LIMIT_MODE& operator++(NOTE_LIMIT_MODE& m)    { m = static_cast<NOTE_LIMIT_MODE>(static_cast<int8_t>(m) + 1); return m; }
inline NOTE_LIMIT_MODE  operator++(NOTE_LIMIT_MODE& m, int) { NOTE_LIMIT_MODE t = m; ++m; return t; }
inline NOTE_LIMIT_MODE& operator--(NOTE_LIMIT_MODE& m)    { m = static_cast<NOTE_LIMIT_MODE>(static_cast<int8_t>(m) - 1); return m; }
inline NOTE_LIMIT_MODE  operator--(NOTE_LIMIT_MODE& m, int) { NOTE_LIMIT_MODE t = m; --m; return t; }
int8_t apply_note_limits(
    int8_t note, 
    NOTE_LIMIT_MODE lowest_note_mode, 
    NOTE_LIMIT_MODE highest_note_mode, 
    int8_t lowest_note, 
    int8_t highest_note
);


// interface for classes that can receive MIDI note data
class IMIDINoteTarget {
  public: 
    virtual void sendNoteOn(uint8_t pitch, uint8_t velocity, uint8_t channel) = 0;
    virtual void sendNoteOff(uint8_t pitch, uint8_t velocity, uint8_t channel) = 0;
};

// interface for classes that can receive MIDI CC data
class IMIDICCTarget {
  protected:
    bool enable_cc_output = true;

  public:
      virtual bool is_cc_output_enabled() {
          return enable_cc_output;
      }
      virtual void set_cc_output_enabled(bool enabled) {
          enable_cc_output = enabled;
      }
      virtual void sendControlChange(uint8_t cc_number, uint8_t value, uint8_t channel) {};
};

class IMIDIProxiedCCTarget : virtual public IMIDICCTarget {
    public:
        virtual void sendProxiedControlChange(uint8_t cc_number, uint8_t value, uint8_t channel) {};
};

class IMIDINoteAndCCTarget : virtual public IMIDICCTarget, virtual public IMIDINoteTarget {

};

// interface for classes that can receive gate messages (ie GateManager); todo: should also make envelope generators implement this
class IGateTarget {
    public:
      virtual void send_gate_on(int8_t bank, int8_t gate) {
          this->send_gate(bank, gate, true);
      }
      virtual void send_gate_off(int8_t bank, int8_t gate) {
          this->send_gate(bank, gate, false);
      }
      virtual void send_gate(int8_t bank, int8_t gate, bool state) = 0;
};


// todo: utilise this!
class IMIDIPitchBendTarget {
    public:
        virtual void sendPitchBend(int16_t bend, uint8_t channel) {};
};


struct midi_note_event_t {
    int8_t note = NOTE_OFF;
    int8_t velocity = MIDI_MAX_VELOCITY;
    int8_t channel = 0;
};
// todo: make a saveloadlib-compatible SaveableMIDINoteArraySetting class that can save/load an array of these
// (performance state like this can be tagged SL_SCOPE_CLIP, so clips and snapshots save it)

