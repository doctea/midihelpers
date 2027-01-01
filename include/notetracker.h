#pragma once

#include "shared_debug.h"
#include "midi_helpers.h"
#include <functional-vlpp.h>

#include <util/atomic.h>

// Tracks which keys are held and which note each one was sent as, so that the right note can be
// stopped later, whatever has happened to the key, chord or octave since. Two keys can be sent as the
// same note; it keeps sounding until both are let go:
//
//   if (!tracker.is_sounding(sent)) send_note_on(sent);
//   tracker.press(key, sent);
//   ...
//   const int8_t finished = tracker.release(key);
//   if (is_valid_note(finished)) send_note_off(finished);
class NoteTracker {
  struct tracked_note_t {
    int8_t refcount = 0;
    int8_t transposed_note = NOTE_OFF;
  };

  int16_t held_note_count = 0;

  tracked_note_t *held_notes = nullptr;     // by key
  uint8_t *sounding_count = nullptr;        // by sent note: how many keys are sending it

  // a key stops sending its note; returns the note if no other key is sending it
  int8_t drop_sent_note(int8_t sent) {
    if (!is_valid_note(sent) || sounding_count[sent] == 0)
      return NOTE_OFF;
    sounding_count[sent]--;
    if (sounding_count[sent] > 0)
      return NOTE_OFF;
    return sent;
  }

  public:
    bool debug = false;

    NoteTracker() {
      held_notes = (tracked_note_t*)calloc(MIDI_NUM_NOTES, sizeof(tracked_note_t));
      sounding_count = (uint8_t*)calloc(MIDI_NUM_NOTES, sizeof(uint8_t));
      for (uint_fast8_t i = 0; i < MIDI_NUM_NOTES; i++)
        held_notes[i].transposed_note = NOTE_OFF;
    }

    // A key went down and was sent as this note (NOTE_OFF if nothing was sent).
    // If the key was already down as a different note, returns that one when nothing else is sending it,
    // so that it can be stopped; otherwise NOTE_OFF.
    int8_t press(int8_t note, int8_t sent) {
      if (!is_valid_note(note))
        return NOTE_OFF;

      tracked_note_t &key = held_notes[note];
      int8_t finished = NOTE_OFF;
      const bool is_new_note = key.refcount == 0 || key.transposed_note != sent;
      if (is_new_note) {
        if (key.refcount > 0)
          finished = drop_sent_note(key.transposed_note);
        key.transposed_note = sent;
        if (is_valid_note(sent))
          sounding_count[sent]++;
      }
      key.refcount++;
      held_note_count++;
      return finished;
    }

    // A key came up. Returns the note to stop, or NOTE_OFF if it's still held or another key is sending
    // the same note.
    int8_t release(int8_t note) {
      if (!is_note_held(note))
        return NOTE_OFF;

      tracked_note_t &key = held_notes[note];
      held_note_count--;
      key.refcount--;
      if (key.refcount > 0)
        return NOTE_OFF;
      const int8_t sent = key.transposed_note;
      key.transposed_note = NOTE_OFF;
      return drop_sent_note(sent);
    }

    // is any held key being sent as this note?
    bool is_sounding(int8_t sent) const {
      return is_valid_note(sent) && sounding_count[sent] > 0;
    }

    // The older names for press() and release(). These return whether the key is held, and whether it
    // isn't any more.
    PROGMEM
    bool held_note_on(int8_t note, int8_t transposed_note) {
      this->press(note, transposed_note);
      return is_note_held(note);
    }
    bool held_note_off(int8_t note) {
      this->release(note);
      return is_valid_note(note) && !is_note_held(note);
    }

    void clear_held() {
      if (held_note_count == 0) {
        return;
      }
      for (uint_fast8_t i = 0; i < MIDI_NUM_NOTES; i++) {
        held_notes[i].transposed_note = NOTE_OFF;
        held_notes[i].refcount = 0;
        sounding_count[i] = 0;
      }
      held_note_count = 0;
    }

    inline uint8_t count_held() {
      return held_note_count;
    }
    int recalculate_count_held() {
      // todo: can probably pre-calculate this when notes are held or released, instead of looping through all notes every check
      int count = 0;
      for (uint_fast8_t i = 0; i < MIDI_NUM_NOTES; i++) {
        if (is_note_held(i)) {
          count++;
        }
      }
      held_note_count = count;
      return count;
    }

    PROGMEM
    // if this note is held, return the note that it was transposed to (or NOTE_OFF if not held)
    int8_t get_transposed_note_for(int8_t note) {
      if (count_held() == 0) {
        return NOTE_OFF;
      }
      if (is_valid_note(note)) {
        return held_notes[note].transposed_note;
      }
      return NOTE_OFF;
    }

    //PROGMEM
    // is this actual note held?
    inline bool is_note_held(int note) {
      if (count_held() == 0) {
        return false;
      }
      if (is_valid_note(note)) {
        return held_notes[note].refcount > 0;
      }
      return false;
    }
    
    // the older name for is_sounding()
    inline bool is_note_held_transposed(int note) {
      return is_valid_note(note) && is_sounding(note);
    }

    // if this note is held in any octave
    inline bool is_note_held_any_octave(int note) {
      if (count_held() == 0) {
        return false;
      }
      if (is_valid_note(note)) {
        note %= 12;
        for (uint_fast8_t i = note; i < MIDI_NUM_NOTES+12; i+=12) {
            if (is_note_held(i)) {
                return true;
            }
        }
      }
      return false;
    }

    // check if this transposed note is held (eg for when displaying what is actually playing) in any octave
    inline bool is_note_held_any_octave_transposed(int note) {
      if (count_held() == 0) {
        return false;
      }
      if (is_valid_note(note)) {
        note %= 12;
        for (uint_fast8_t i = note; i < MIDI_NUM_NOTES+12; i+=12) {
          if (is_note_held_transposed(i)) {
            return true;
          }
        }
      }
      return false;
    }

    using foreach_func_def = vl::Func<void(int8_t note, int8_t transposed_note)>;

    // run a callback function for every note that is currently held
    // passes the transposed note as well as the original note, for use in display or 
    //when needing to know what the note was transposed to for when releasing notes or re-quantising them
    //PROGMEM // never seem to get any notes out if this is enabled!?
    int foreach_note(foreach_func_def func) {
      if (count_held() == 0) {
        return 0;
      }
      //return 0;
      int_fast8_t dealt_with = 0;
      /*uint_fast8_t reprocessed_notes = 0;
      uint32_t time = millis();*/

      int count = count_held();
      for (uint_fast8_t i = 0; i < MIDI_NUM_NOTES; i++) {
        if (is_note_held(i)) {
          //ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { // hmmmm... never seem to get any notes out if this is enabled!
          uint32_t time = micros();
          func(i, held_notes[i].transposed_note);
          dealt_with++;
          if (debug) Serial_printf("foreach_note: dealt with %i notes (expected %) in %i us\n", dealt_with, count, micros()-time);
          if (dealt_with >= count)
            break;
          //}
        }
      }

      //if (debug) Serial.printf("foreach_note: dealt with %i notes (expected %i) in %ums\n", dealt_with, count_held(), millis()-time);
      return dealt_with;
    }

    // get a string of all held notes and their transposed notes for display or debugging
    const char *get_held_notes_c() {
      static char buffer[256];
      buffer[0] = 0;
      if (count_held() == 0) {
        return buffer;
      }
      uint_fast8_t dealt_with = 0;
      for (uint_fast8_t i = 0; i < MIDI_NUM_NOTES; i++) {
        if (is_note_held(i)) {
          sprintf(buffer + strlen(buffer), "%-3s=>%-3s", get_note_name_c(i), get_note_name_c(held_notes[i].transposed_note));
          dealt_with++;
          if (dealt_with >= count_held())
            break;
        }
      }
      return buffer;
    }

    PROGMEM
    // get the original note for a given index of held notes (eg for when displaying what is actually playing)
    int get_held_note_index(int index) {
      if (count_held() == 0) {
        return NOTE_OFF;
      }
      int count = 0;
      index %= count_held();
      for (uint_fast8_t i = 0; i < MIDI_NUM_NOTES; i++) {
        if (is_note_held(i)) {
          if (count == index) {
            return i;
          }
          count++;
        }
      }
      return NOTE_OFF;
    }

};