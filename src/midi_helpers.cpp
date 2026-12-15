#ifdef ARDUINO
  #include <Arduino.h>
#else
  #include <string.h>
#endif  
#include "midi_helpers.h"

#include "Drums.h"

String get_note_name(int pitch) {
  if (!is_valid_note(pitch)) {
    String s = "_"; 
    return s;
  }
  int octave = pitch / 12;
  int chromatic_degree = pitch % 12; 
  const String note_names[] = {
    F("C"), F("C#"), F("D"), F("D#"), F("E"), F("F"), F("F#"), F("G"), F("G#"), F("A"), F("A#"), F("B")
  };
  
  String s = note_names[chromatic_degree] + String(octave);
  return s;
}

const char *note_names[] = {
  "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

const char *format_note_name(char *buffer, size_t buffer_size, int pitch, int channel, bool include_octave) {
  if (!is_valid_note(pitch)) {
    snprintf(buffer, buffer_size, "_");
  } else if (channel==GM_CHANNEL_DRUMS && pitch>=GM_NOTE_MINIMUM && pitch<=GM_NOTE_MAXIMUM) {
    snprintf(buffer, buffer_size, "%s", gm_drum_names[pitch-GM_NOTE_MINIMUM]);
  } else if (include_octave) {
    snprintf(buffer, buffer_size, "%s%i", note_names[pitch % 12], pitch / 12);
  } else {
    snprintf(buffer, buffer_size, "%s", note_names[pitch % 12]);
  }
  return buffer;
}

// optional second argument 'channel' defaults to 1 if not provided
const char *get_note_name_c(int pitch, int channel, bool include_octave) {
  if (!is_valid_note(pitch)) {
    return "_";
  }
  
  if (channel==GM_CHANNEL_DRUMS && pitch>=GM_NOTE_MINIMUM && pitch<=GM_NOTE_MAXIMUM) {
    return gm_drum_names[pitch-GM_NOTE_MINIMUM];
  }

  // to allow using multiple note_names in long printf's, store the last 5
  const int_fast8_t NUMBER_BUFFERS = 5; // how many different note names we allow to render at a time
  static char note_name[NUMBER_BUFFERS][NOTE_NAME_LENGTH];
  static int_fast8_t count = 0;
  count++;
  if (count>=NUMBER_BUFFERS) count = 0;
  return format_note_name(note_name[count], NOTE_NAME_LENGTH, pitch, channel, include_octave);
}

bool is_valid_note(int8_t note) {
    return note >= 0 && note < MIDI_NUM_NOTES;
}


int8_t apply_note_limits(
    int8_t note, 
    NOTE_LIMIT_MODE lowest_note_mode, 
    NOTE_LIMIT_MODE highest_note_mode, 
    int8_t lowest_note, 
    int8_t highest_note
) {
  
    // todo: probably move this transpose and quantise logic somewhere else
    // todo: verify the logic here works as expected

    if (!is_valid_note(note)) 
      // passed an invalid note, so discard it immediately
      // this might happen if the calling function has added a base octave to a note 
      // and the result is over 127; todo: we might want to handle that situation differently
      // and still wrap the note back into range..?  would need to use int16_t for note arg,
      // or maybe check the maths on negatives
      return NOTE_OFF;

    // check, and either ignore or wrap the note to within lower bounds
    if (lowest_note_mode == NOTE_LIMIT_MODE::TRANSPOSE) {
        // transpose the note to within the allowed range
        while (is_valid_note(note) && note < lowest_note) {
            note += 12;
        }
    } else if (lowest_note_mode == NOTE_LIMIT_MODE::IGNORE) {
        // if the note is below the allowed range, just ignore it
        if (!is_valid_note(note) || note < lowest_note) {
            return NOTE_OFF;
        }
    }

    // check, and either ignore or wrap the note to within lower bounds
    if (highest_note_mode == NOTE_LIMIT_MODE::TRANSPOSE) {
        // transpose the note to within the allowed range
        while (is_valid_note(note) && note > highest_note) {
            note -= 12;
        }
    } else if (highest_note_mode == NOTE_LIMIT_MODE::IGNORE) {
        // if the note is above the allowed range, just ignore it
        if (!is_valid_note(note) || note > highest_note) {
            return NOTE_OFF;
        }
    }

    if (!is_valid_note(note)) 
      // if the note has been wrapped but we've still ended up with an invalid note then we
      // need to make sure to return a NOTE_OFF
      note = NOTE_OFF;

    return note;
}
