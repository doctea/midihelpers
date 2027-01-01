// test_arranger.cpp
// Native Unity tests for the Arranger state machine.

#include <unity.h>

// Stubs must come before any midihelpers headers
#include "Arduino.h"

// Pull in arranger with full feature set
// (these are already set via build_flags but guard them here for clarity)

#include "arranger.h"

// ── Test helper globals ─────────────────────────────────────────────────

// Advance ticks by one full bar and call on_bar() on the arranger.
// bar_number arg mirrors what the real clock passes (BPM_CURRENT_BAR_OF_PHRASE).
static void tick_one_bar(Arranger* a) {
    ticks += (uint32_t)TICKS_PER_BAR;
    a->on_bar(0 /* bar_number not used by implementation logic */);
}

static void tick_bars(Arranger* a, int n) {
    for (int i = 0; i < n; i++) tick_one_bar(a);
}

// ── Unity lifecycle ────────────────────────────────────────────────────

void setUp() {
    // Reset global bpm state before every test
    ticks           = 0;
    ts_phase_offset = 0;
#ifdef ENABLE_TIME_SIGNATURE
    current_time_signature = { DEFAULT_TIME_SIGNATURE_NUMERATOR, DEFAULT_TIME_SIGNATURE_DENOMINATOR };
#endif
}

void tearDown() {}

// ── Tests ──────────────────────────────────────────────────────────────

// After on_restart() the arranger is at playlist slot 0, section comes from
// that slot, and current_bar is -1 (will become 0 on first on_bar()).
void test_on_restart_initial_state() {
    Arranger a;
    a.setup_saveable_settings();
    a.playlist.entries[0] = { 2, 1, 0 };   // slot 0 → section 2
    a.on_restart();

    TEST_ASSERT_EQUAL_INT(0,  a.playlist_position);
    TEST_ASSERT_EQUAL_INT(2,  a.current_section);
    TEST_ASSERT_EQUAL_INT(-1, a.current_bar);
    TEST_ASSERT_EQUAL_INT(0,  a.current_section_plays);
    TEST_ASSERT_EQUAL_INT(-1, a.pending_jump_section);
    TEST_ASSERT_EQUAL_INT(-1, a.pending_jump_bar);
}

// After one on_bar() following on_restart(), current_bar should be 0 (not 1).
void test_first_bar_after_restart_is_zero() {
    Arranger a;
    a.setup_saveable_settings();
    a.on_restart();

    tick_one_bar(&a);
    TEST_ASSERT_EQUAL_INT(0, a.current_bar);
}

// Basic bar advance: 8-bar section, bars should cycle 0..7 and wrap back.
void test_basic_bar_advance() {
    Arranger a;
    a.setup_saveable_settings();
    a.song_sections[0].length = 8;
    a.on_restart();

    for (int expected = 0; expected < 8; expected++) {
        tick_one_bar(&a);
        TEST_ASSERT_EQUAL_INT(expected, a.current_bar);
    }
    // Bar 8 wraps back to 0
    tick_one_bar(&a);
    TEST_ASSERT_EQUAL_INT(0, a.current_bar);
}

// In LOOP_BAR mode, current_bar stays at 0 after on_restart().
void test_advance_bar_false_stays_at_zero() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_BAR);
    a.on_restart();

    tick_bars(&a, 8);
    TEST_ASSERT_EQUAL_INT(0, a.current_bar);
}

// Playlist advances after section length bars, not bars_per_phrase.
// Standard section: length=8, bars_per_phrase=4 (2 phrases per section play).
// Advance fires after all 8 bars, NOT at the phrase boundary at bar 4.
void test_section_length_triggers_playlist_advance() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;  // 2 phrases per section — must NOT trigger advance
    a.playlist.entries[0] = { 0, 1, 0 };
    a.playlist.entries[1] = { 1, 1, 0 };
    a.on_restart();

    tick_bars(&a, 4);  // first phrase done — must NOT advance yet
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);
    tick_bars(&a, 3);  // 7 bars total — still not done
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);
    tick_bars(&a, 1);  // 8th bar — advance
    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
}

// max_bars on a playlist entry overrides section length.
// Section has length=8 but entry caps it at 4: advance fires after 4 bars.
void test_max_bars_override() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;  // full section is 8 bars
    a.song_sections[0].bars_per_phrase = 4;
    a.playlist.entries[0] = { 0, 1, 4 };    // max_bars=4: exit after half the section
    a.playlist.entries[1] = { 1, 1, 0 };
    a.on_restart();

    tick_bars(&a, 3);  // not yet
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);
    tick_bars(&a, 1);  // 4th bar → advance (ignoring remaining 4 bars of full section)
    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
}

// Section with repeats=3: playlist should advance only after the 3rd full section play.
// Standard section: length=8, bars_per_phrase=4 → 3×8=24 bars total before advance.
void test_multiple_repeats() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;
    a.playlist.entries[0] = { 0, 3, 0 };  // repeat 3 times → 3×8=24 bars total
    a.playlist.entries[1] = { 1, 1, 0 };
    a.on_restart();

    // Play 1 (bars 1-8)
    tick_bars(&a, 8);
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);

    // Play 2 (bars 9-16)
    tick_bars(&a, 8);
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);

    // Play 3 (bars 17-24) — advances on the 24th bar
    tick_bars(&a, 8);
    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
}

// Last playlist slot wraps back around to slot 0.
// Standard section length=8; after NUM_PLAYLIST_SLOTS×8 bars we're back at slot 0.
void test_playlist_wraparound() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;
    for (int i = 0; i < NUM_PLAYLIST_SLOTS; i++) {
        a.playlist.entries[i] = { 0, 1, 0 };
    }
    a.on_restart();

    // Advance through all 16 slots (16×8=128 bars) and confirm wraparound
    tick_bars(&a, NUM_PLAYLIST_SLOTS * 8);
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);
}

// LOOP_SECTION mode: section should not advance no matter how many bars pass.
void test_advance_playlist_false() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_SECTION);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;
    a.playlist.entries[0] = { 0, 1, 0 };
    a.playlist.entries[1] = { 1, 1, 0 };
    a.on_restart();

    tick_bars(&a, 40);  // 5 full sections worth — must never advance
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);
}

// pending_jump_section is consumed at the next on_bar() and the correct
// section is loaded.
void test_pending_jump_section() {
    Arranger a;
    a.setup_saveable_settings();
    a.on_restart();
    tick_one_bar(&a);  // current_bar = 0

    a.pending_jump_section = 3;
    tick_one_bar(&a);

    TEST_ASSERT_EQUAL_INT(3,  a.current_section);
    TEST_ASSERT_EQUAL_INT(-1, a.pending_jump_section);
    // current_bar should now be -1 (change_section resets it); next tick → 0
    TEST_ASSERT_EQUAL_INT(-1, a.current_bar);
}

// pending_jump_bar is consumed at the next on_bar() and the correct bar is set.
void test_pending_jump_bar() {
    Arranger a;
    a.setup_saveable_settings();
    a.song_sections[0].length = 8;
    a.on_restart();
    tick_bars(&a, 4);  // current_bar = 3

    a.pending_jump_bar = 6;
    tick_one_bar(&a);

    TEST_ASSERT_EQUAL_INT(6, a.current_bar);
    TEST_ASSERT_EQUAL_INT(-1, a.pending_jump_bar);
}

// change_section() applies the section's time signature.
void test_time_sig_applied_on_section_change() {
    Arranger a;
    a.setup_saveable_settings();
    a.song_sections[2].time_signature = { 3, 4 };
    a.on_restart();

    a.change_section(2);

    TEST_ASSERT_EQUAL_UINT8(3, current_time_signature.numerator);
    TEST_ASSERT_EQUAL_UINT8(4, current_time_signature.denominator);
}

// on_after_load() reapplies the active section's time signature.
void test_on_after_load_applies_time_sig() {
    Arranger a;
    a.setup_saveable_settings();
    a.song_sections[1].time_signature = { 6, 8 };
    a.current_section = 1;
    a.on_after_load();

    TEST_ASSERT_EQUAL_UINT8(6, current_time_signature.numerator);
    TEST_ASSERT_EQUAL_UINT8(8, current_time_signature.denominator);
}

// When disabled, on_bar() is a no-op.
void test_disabled_noop() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_enabled(false);
    a.on_restart();
    tick_bars(&a, 8);

    // current_bar should remain -1 (change_section sets it, but on_bar is skipped)
    TEST_ASSERT_EQUAL_INT(-1, a.current_bar);
}

// Every section name must resolve to a valid (non-negative) index within bounds.
// Regression for NUM_SONG_SECTIONS being one less than the names array length,
// causing "Outro" (the last name) to return -1 and silently play the wrong section.
void test_all_section_names_resolve() {
    for (int i = 0; i < NUM_SONG_SECTIONS; i++) {
        const char* name = get_section_name(i);
        TEST_ASSERT_NOT_NULL(name);
        int8_t idx = get_section_idx_for_name(name);
        char msg[64];
        snprintf(msg, sizeof(msg), "Section %d ('%s') resolves to %d", i, name, (int)idx);
        TEST_ASSERT_EQUAL_INT_MESSAGE(i, (int)idx, msg);
    }
}

// The default playlist_t (constructed without changes) must have no -1 section
// indices — a -1 causes change_section() to wrap to the last section silently.
void test_default_playlist_no_invalid_sections() {
    playlist_t p;
    for (int i = 0; i < NUM_PLAYLIST_SLOTS; i++) {
        char msg[64];
        snprintf(msg, sizeof(msg), "Slot %d has invalid section index %d", i, (int)p.entries[i].section);
        TEST_ASSERT_TRUE_MESSAGE(p.entries[i].section >= 0, msg);
        TEST_ASSERT_TRUE_MESSAGE(p.entries[i].section < NUM_SONG_SECTIONS, msg);
    }
}

// Walk through each section in PLAYLIST mode using tick_bars only.
// Verifies that bars advance within each section and the playlist slot increments
// after the phrase boundary.
void test_full_playlist() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    for (int i = 0; i < NUM_SONG_SECTIONS; i++) {
        a.song_sections[i].length         = 8;  // standard section length
        a.song_sections[i].bars_per_phrase = 4;  // 2 phrases per play — must not trigger advance mid-section
        a.playlist.entries[i] = { (int8_t)i, 1, 0 };
    }
    // Remaining slots reference section 0 so wraparound is safe
    for (int i = NUM_SONG_SECTIONS; i < NUM_PLAYLIST_SLOTS; i++) {
        a.playlist.entries[i] = { 0, 1, 0 };
    }
    a.on_restart();

    for (int slot = 0; slot < NUM_SONG_SECTIONS; slot++) {
        char msg[64];
        snprintf(msg, sizeof(msg), "Expected playlist slot %d", slot);
        TEST_ASSERT_EQUAL_INT_MESSAGE(slot, a.playlist_position, msg);

        // Mid-section phrase boundary must NOT fire the advance
        tick_bars(&a, 4);
        TEST_ASSERT_EQUAL_INT_MESSAGE(slot, a.playlist_position, msg);

        // Second half of section — advance fires on bar 8
        tick_bars(&a, 4);
    }
    // After all 10 sections, should be sitting at the first overflow slot
    TEST_ASSERT_EQUAL_INT(NUM_SONG_SECTIONS, a.playlist_position);
}

// ── Inactive slot tests ────────────────────────────────────────────────

// A slot with repeats==0 is inactive: move_next_playlist() must skip it.
void test_inactive_slot_skipped() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;
    a.song_sections[2].length         = 8;
    a.song_sections[2].bars_per_phrase = 4;
    a.playlist.entries[0] = { 0, 1, 0 };   // active
    a.playlist.entries[1] = { 1, 0, 0 };   // inactive (repeats=0) — must be skipped
    a.playlist.entries[2] = { 2, 1, 0 };   // active
    // rest stay at default
    a.on_restart();
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);

    tick_bars(&a, 4);   // mid-section phrase boundary — must NOT advance
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);
    tick_bars(&a, 4);   // completes section → skips inactive slot 1, lands on slot 2
    TEST_ASSERT_EQUAL_INT(2, a.playlist_position);
}

// Multiple consecutive inactive slots are all skipped.
void test_multiple_inactive_slots_skipped() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;
    a.song_sections[4].length         = 8;
    a.song_sections[4].bars_per_phrase = 4;
    a.playlist.entries[0] = { 0, 1, 0 };   // active
    a.playlist.entries[1] = { 1, 0, 0 };   // inactive
    a.playlist.entries[2] = { 2, 0, 0 };   // inactive
    a.playlist.entries[3] = { 3, 0, 0 };   // inactive
    a.playlist.entries[4] = { 4, 1, 0 };   // active
    a.on_restart();

    tick_bars(&a, 8);  // complete section 0 → skip slots 1-3, land on slot 4
    TEST_ASSERT_EQUAL_INT(4, a.playlist_position);
}

// If all slots are inactive, move_next_playlist() stays put rather than crashing.
void test_all_inactive_stays_put() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    for (int i = 0; i < NUM_PLAYLIST_SLOTS; i++) {
        a.playlist.entries[i] = { 0, 0, 0 };  // all inactive
    }
    // on_restart() will land on slot 0 (fallback) and call change_section
    a.on_restart();
    int pos_before = a.playlist_position;

    a.move_next_playlist();
    TEST_ASSERT_EQUAL_INT(pos_before, a.playlist_position);
}

// on_restart() skips leading inactive slots and starts at the first active one.
void test_restart_skips_inactive_leading_slots() {
    Arranger a;
    a.setup_saveable_settings();
    a.playlist.entries[0] = { 0, 0, 0 };   // inactive
    a.playlist.entries[1] = { 0, 0, 0 };   // inactive
    a.playlist.entries[2] = { 3, 1, 0 };   // first active
    a.on_restart();
    TEST_ASSERT_EQUAL_INT(2, a.playlist_position);
    TEST_ASSERT_EQUAL_INT(3, a.current_section);
}

// After a playlist advance current_bar must be 0 immediately, not -1.
// set_time_signature() inside change_section() anchors ts_phase_offset = ticks,
// so LoopMarkerPanel considers this bar as bar 1 of the new section.
// If current_bar stayed at -1 the bar indicator would lag one bar behind.
void test_current_bar_synced_after_playlist_advance() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;
    a.song_sections[1].length         = 8;
    a.song_sections[1].bars_per_phrase = 4;
    a.playlist.entries[0] = { 0, 1, 0 };
    a.playlist.entries[1] = { 1, 1, 0 };
    a.on_restart();

    tick_bars(&a, 8);  // completes section 0 → advance to slot 1

    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
    // current_bar must already be 0 (not -1) on the very bar of the advance.
    TEST_ASSERT_EQUAL_INT(0, a.current_bar);
}

// ── Uncommon value tests ───────────────────────────────────────────────

// bars_per_phrase is purely a musical subdivision and must never control
// when the playlist advances, even when set to a value that evenly divides
// the section length.
void test_bars_per_phrase_does_not_control_advance() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 2;  // 4 phrases per section — none should fire advance
    a.playlist.entries[0] = { 0, 1, 0 };
    a.playlist.entries[1] = { 1, 1, 0 };
    a.on_restart();

    // Check at every phrase boundary: 2, 4, 6 bars — all must still be slot 0
    for (int bar = 2; bar < 8; bar += 2) {
        tick_bars(&a, 2);
        char msg[64];
        snprintf(msg, sizeof(msg), "Should still be slot 0 after %d bars", bar);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, a.playlist_position, msg);
    }
    // 8th bar — advance fires
    tick_bars(&a, 2);
    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
}

// repeats=2 with a standard section: 2×8=16 bars before advance.
void test_two_repeats_standard_section() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;
    a.playlist.entries[0] = { 0, 2, 0 };  // 2 repeats → 16 bars
    a.playlist.entries[1] = { 1, 1, 0 };
    a.on_restart();

    tick_bars(&a, 8);   // first play done — must still be slot 0
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);
    tick_bars(&a, 7);   // 15 bars — one short
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);
    tick_bars(&a, 1);   // 16th bar — advance
    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
}

// max_bars smaller than bars_per_phrase: exits mid-phrase cleanly.
void test_max_bars_smaller_than_bars_per_phrase() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;
    a.playlist.entries[0] = { 0, 1, 2 };  // exit after just 2 bars (half a phrase)
    a.playlist.entries[1] = { 1, 1, 0 };
    a.on_restart();

    tick_bars(&a, 1);
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);
    tick_bars(&a, 1);  // 2nd bar → advance
    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
}

// max_bars larger than section length: treats max_bars as the actual limit,
// allowing the section to play longer than its normal chord-grid length.
void test_max_bars_larger_than_section_length() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 4;
    a.song_sections[0].bars_per_phrase = 4;
    a.playlist.entries[0] = { 0, 1, 12 }; // max_bars=12 overrides length=4
    a.playlist.entries[1] = { 1, 1, 0 };
    a.on_restart();

    tick_bars(&a, 4);   // section length reached — must NOT advance (max_bars wins)
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);
    tick_bars(&a, 8);   // 12 bars total → advance
    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
}

// ── Mode-switch and load-sync tests ───────────────────────────────────

// LOOP_BAR mode: the clock must never auto-advance current_bar.
void test_loop_bar_mode_freezes_bar() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_BAR);
    a.song_sections[0].length = 8;
    a.on_restart();

    tick_bars(&a, 16);  // 16 bars — bar must stay at 0
    TEST_ASSERT_EQUAL_INT(0, a.current_bar);
}

// Switching playback mode resets section_bar_count so the current section
// plays its full length in the new mode before the playlist advances.
// Without the reset, a mid-section switch to LOOP_PLAYLIST could fire the
// advance after only the remaining bars instead of the full section length.
void test_mode_switch_resets_bar_count() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;
    a.song_sections[1].length         = 8;
    a.playlist.entries[0] = { 0, 1, 0 };
    a.playlist.entries[1] = { 1, 1, 0 };
    a.on_restart();

    tick_bars(&a, 4);   // section_bar_count = 4, halfway through
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);

    // Detour through LOOP_SECTION and back — bar count must be zeroed each time
    a.set_playback_mode(Arranger::LOOP_SECTION);
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);

    // Must take a full 8 bars from here, not just the remaining 4
    tick_bars(&a, 7);
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);
    tick_bars(&a, 1);   // 8th bar after reset → advance
    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
}

// on_after_load() resets section_bar_count so a mid-section load does not
// cause a premature or immediate playlist advance.
void test_after_load_resets_bar_count() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;
    a.song_sections[1].length         = 8;
    a.playlist.entries[0] = { 0, 1, 0 };
    a.playlist.entries[1] = { 1, 1, 0 };
    a.on_restart();

    tick_bars(&a, 5);   // section_bar_count = 5 (3 bars from end)
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);

    a.on_after_load();  // simulates a preset load — must zero section_bar_count

    // Should now take the full 8 bars, not just the 3 remaining before load
    tick_bars(&a, 7);
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);
    tick_bars(&a, 1);   // 8th bar after reset → advance
    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
}

// on_after_load() must NOT reset ts_phase_offset when the time signature
// matches what is already active.  Disrupting ts_phase_offset mid-phrase
// would shift the LoopMarkerPanel position and throw everything out of sync.
void test_after_load_no_phase_disruption_same_ts() {
    Arranger a;
    a.setup_saveable_settings();
    // Section 0 uses the default 4/4 — same as current_time_signature at boot.
    a.song_sections[0].time_signature = { DEFAULT_TIME_SIGNATURE_NUMERATOR,
                                           DEFAULT_TIME_SIGNATURE_DENOMINATOR };
    a.on_restart();
    tick_bars(&a, 3);   // run the clock on a bit

    uint32_t phase_before = ts_phase_offset;

    a.on_after_load();  // same ts: must not touch ts_phase_offset

    TEST_ASSERT_EQUAL_UINT32(phase_before, ts_phase_offset);
}

// on_after_load() DOES re-anchor ts_phase_offset when the time signature
// differs from the currently active one (e.g. project saved in 3/4, loaded
// while clock is running in 4/4).
void test_after_load_reanchors_phase_on_ts_change() {
    Arranger a;
    a.setup_saveable_settings();
    a.song_sections[0].time_signature = { 3, 4 };  // different from default 4/4
    a.current_section = 0;

    tick_bars(&a, 3);   // run the clock so ts_phase_offset != ticks
    uint32_t phase_before = ts_phase_offset;

    a.on_after_load();

    TEST_ASSERT_EQUAL_UINT8(3, current_time_signature.numerator);
    TEST_ASSERT_EQUAL_UINT8(4, current_time_signature.denominator);
    // Phase must have been re-anchored (ts_phase_offset now equals ticks at load moment)
    TEST_ASSERT_NOT_EQUAL(phase_before, ts_phase_offset);
    TEST_ASSERT_EQUAL_UINT32(ticks, ts_phase_offset);
}

// ── Time signature tests ───────────────────────────────────────────────

// change_section() applies the new section's time signature immediately.
// Verify ts_phase_offset is anchored at the current tick so LoopMarkerPanel
// starts at position 0 for the new metre.
void test_time_sig_applied_on_playlist_advance() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;
    a.song_sections[0].time_signature  = { 4, 4 };
    a.song_sections[1].length         = 8;
    a.song_sections[1].bars_per_phrase = 4;
    a.song_sections[1].time_signature  = { 3, 4 };
    a.playlist.entries[0] = { 0, 1, 0 };
    a.playlist.entries[1] = { 1, 1, 0 };
    a.on_restart();

    TEST_ASSERT_EQUAL_UINT8(4, current_time_signature.numerator);

    tick_bars(&a, 8);   // complete section 0 → advance to section 1 (3/4)

    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
    TEST_ASSERT_EQUAL_UINT8(3, current_time_signature.numerator);
    TEST_ASSERT_EQUAL_UINT8(4, current_time_signature.denominator);
    // ts_phase_offset must be anchored at the tick of the advance so that
    // BPM_PHASE_TICKS(ticks) resets to 0 for the new section.
    TEST_ASSERT_EQUAL_UINT32(ticks, ts_phase_offset);
}

// Walk 4/4 → 3/4 → 5/4 matching the user's hardware test.
// Each section must apply its own time signature and bar-count correctly.
void test_time_sig_sequence_4_4_to_3_4_to_5_4() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);

    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;
    a.song_sections[0].time_signature  = { 4, 4 };

    a.song_sections[1].length         = 8;
    a.song_sections[1].bars_per_phrase = 4;
    a.song_sections[1].time_signature  = { 3, 4 };

    a.song_sections[2].length         = 8;
    a.song_sections[2].bars_per_phrase = 4;
    a.song_sections[2].time_signature  = { 5, 4 };

    a.playlist.entries[0] = { 0, 1, 0 };
    a.playlist.entries[1] = { 1, 1, 0 };
    a.playlist.entries[2] = { 2, 1, 0 };
    a.on_restart();

    // Section 0: 4/4 — TICKS_PER_BAR = 24*4 = 96 ticks/bar
    TEST_ASSERT_EQUAL_UINT8(4, current_time_signature.numerator);
    tick_bars(&a, 8);
    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);

    // Section 1: 3/4 — TICKS_PER_BAR = 24*3 = 72 ticks/bar
    TEST_ASSERT_EQUAL_UINT8(3, current_time_signature.numerator);
    TEST_ASSERT_EQUAL_UINT8(4, current_time_signature.denominator);
    tick_bars(&a, 7);   // 7 bars of 3/4 — not yet
    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
    tick_bars(&a, 1);   // 8th bar → advance
    TEST_ASSERT_EQUAL_INT(2, a.playlist_position);

    // Section 2: 5/4
    TEST_ASSERT_EQUAL_UINT8(5, current_time_signature.numerator);
    TEST_ASSERT_EQUAL_UINT8(4, current_time_signature.denominator);
    tick_bars(&a, 8);
    TEST_ASSERT_EQUAL_INT(3, a.playlist_position);
}

// ts_phase_offset reset: after each section change LoopMarkerPanel's
// BPM_PHASE_TICKS(ticks) % TICKS_PER_PHRASE must be 0 at the section boundary.
// This test simply verifies that ts_phase_offset equals the current ticks value
// immediately after each playlist advance.
void test_ts_phase_offset_reset_on_section_change() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);

    a.song_sections[0].length        = 8;
    a.song_sections[0].time_signature = { 4, 4 };
    a.song_sections[1].length        = 8;
    a.song_sections[1].time_signature = { 3, 4 };
    a.song_sections[2].length        = 8;
    a.song_sections[2].time_signature = { 5, 4 };

    a.playlist.entries[0] = { 0, 1, 0 };
    a.playlist.entries[1] = { 1, 1, 0 };
    a.playlist.entries[2] = { 2, 1, 0 };
    a.on_restart();

    tick_bars(&a, 8);
    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
    TEST_ASSERT_EQUAL_UINT32(ticks, ts_phase_offset);  // anchored at section 1 start

    tick_bars(&a, 8);
    TEST_ASSERT_EQUAL_INT(2, a.playlist_position);
    TEST_ASSERT_EQUAL_UINT32(ticks, ts_phase_offset);  // anchored at section 2 start
}

// Bar counting is correct in non-4/4 time: the arranger counts on_bar() calls
// (not ticks), so the section length in bars behaves the same regardless of metre.
void test_bar_counting_in_3_4() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.song_sections[0].length         = 8;
    a.song_sections[0].bars_per_phrase = 4;
    a.song_sections[0].time_signature  = { 3, 4 };
    a.playlist.entries[0] = { 0, 1, 0 };
    a.playlist.entries[1] = { 1, 1, 0 };
    a.on_restart();

    tick_bars(&a, 4);   // half done — must NOT advance
    TEST_ASSERT_EQUAL_INT(0, a.playlist_position);
    TEST_ASSERT_EQUAL_INT(3, a.current_bar);

    tick_bars(&a, 4);   // 8 bars total → advance
    TEST_ASSERT_EQUAL_INT(1, a.playlist_position);
    TEST_ASSERT_EQUAL_INT(0, a.current_bar);
}

void test_grid_second_round_trip() {
    Arranger a;
    a.setup_saveable_settings();
    a.song_sections[3].grid[1]        = chord_identity_t{ CHORD::SEVENTH, 5, 2 };
    a.song_sections[3].grid_second[1] = chord_identity_t{ CHORD::SUS4, 4, 1 };
    a.song_sections[3].grid_second[7] = chord_identity_t{ CHORD::TRIAD, 2, 0 };

    int i1 = a.find_setting_index("section_3_grid");
    int i2 = a.find_setting_index("section_3_grid2");
    TEST_ASSERT_TRUE(i1 >= 0);
    TEST_ASSERT_TRUE(i2 >= 0);

    char line1[SL_MAX_LINE], line2[SL_MAX_LINE];
    strcpy(line1, strchr(a.settings[i1].setting->get_line(), '=') + 1);
    strcpy(line2, strchr(a.settings[i2].setting->get_line(), '=') + 1);

    Arranger b;
    b.setup_saveable_settings();
    TEST_ASSERT_TRUE(b.settings[i1].setting->parse_key_value("section_3_grid", line1));
    TEST_ASSERT_TRUE(b.settings[i2].setting->parse_key_value("section_3_grid2", line2));

    for (int c = 0; c < CHORDS_PER_SECTION; c++) {
        TEST_ASSERT_FALSE(a.song_sections[3].grid[c].diff(b.song_sections[3].grid[c]));
        TEST_ASSERT_FALSE(a.song_sections[3].grid_second[c].diff(b.song_sections[3].grid_second[c]));
    }
    TEST_ASSERT_EQUAL_INT(4, b.song_sections[3].grid_second[1].degree);
    TEST_ASSERT_EQUAL_INT(CHORD::SUS4, b.song_sections[3].grid_second[1].type);
    TEST_ASSERT_EQUAL_INT(5, b.song_sections[3].grid[1].degree);
}

// Borrowed chords are saved after the rest, so that files without them still load, and read as not borrowed.
void test_grid_borrowed_round_trip() {
    chord_identity_t grid[CHORDS_PER_SECTION];
    SaveableSectionGridSetting setting("grid", "", grid);
    grid[0] = chord_identity_t{ CHORD::TRIAD, 1, 0 };
    char old_line[SL_MAX_LINE], line[SL_MAX_LINE];
    strcpy(old_line, strchr(setting.get_line(), '=') + 1);
    TEST_ASSERT_NULL(strchr(old_line, ','));
    TEST_ASSERT_EQUAL_INT(CHORDS_PER_SECTION * 6, strlen(old_line));

    grid[2] = chord_identity_t{ CHORD::SEVENTH, 4, 1, 5 };
    strcpy(line, strchr(setting.get_line(), '=') + 1);
    grid[2] = chord_identity_t();
    TEST_ASSERT_TRUE(setting.parse_key_value("grid", line));
    TEST_ASSERT_EQUAL_INT(5, grid[2].borrowed_scale);
    TEST_ASSERT_EQUAL_INT(4, grid[2].degree);
    TEST_ASSERT_FALSE(grid[0].is_borrowed());

    TEST_ASSERT_TRUE(setting.parse_key_value("grid", old_line));
    TEST_ASSERT_FALSE(grid[2].is_borrowed());
}

// ── Entry point ────────────────────────────────────────────────────────

void test_phrase_section_waits_for_boundary_and_overrides_playlist() {
    Arranger a;
    a.setup_saveable_settings();
    a.playlist.entries[0] = { 0, 1, 0 };
    a.song_sections[2].time_signature = { 3, 4 };
    a.set_playback_mode(Arranger::LOOP_PLAYLIST);
    a.on_restart();
    tick_one_bar(&a);
    TEST_ASSERT_TRUE(a.queue_phrase_section(2));
    tick_one_bar(&a);
    a.on_end_phrase(0);
    TEST_ASSERT_EQUAL_INT(0, a.current_section);
    a.on_phrase(1);
    a.on_bar(0);
    TEST_ASSERT_EQUAL_INT(2, a.current_section);
    TEST_ASSERT_TRUE(a.is_section_mode());
    TEST_ASSERT_EQUAL_INT(0, a.current_bar);
    TEST_ASSERT_EQUAL_UINT8(3, current_time_signature.numerator);
    TEST_ASSERT_EQUAL_UINT32(ticks, ts_phase_offset);
}

void test_phrase_section_cadence_and_cancellation() {
    Arranger a;
    a.setup_saveable_settings();
    a.set_progression_cadence(Arranger::PROGRESSION_PER_PHRASE);
    a.on_restart();
    TEST_ASSERT_FALSE(a.queue_phrase_section(NUM_SONG_SECTIONS));
    TEST_ASSERT_TRUE(a.queue_phrase_section(1));
    a.cancel_phrase_section();
    a.on_phrase(1);
    TEST_ASSERT_EQUAL_INT(0, a.current_section);
    TEST_ASSERT_TRUE(a.queue_phrase_section(1));
    a.on_phrase(2);
    a.on_bar(0);
    TEST_ASSERT_EQUAL_INT(1, a.current_section);
    TEST_ASSERT_EQUAL_INT(0, a.current_bar);
    TEST_ASSERT_TRUE(a.queue_phrase_section(2));
    a.on_restart();
    a.on_phrase(3);
    TEST_ASSERT_EQUAL_INT(0, a.current_section);
    TEST_ASSERT_TRUE(a.queue_phrase_section(2));
    a.on_after_load();
    a.on_phrase(4);
    TEST_ASSERT_EQUAL_INT(0, a.current_section);
    a.queue_jump(3, 4);
    TEST_ASSERT_TRUE(a.queue_phrase_section(2));
    a.set_enabled(false);
    a.on_phrase(5);
    TEST_ASSERT_EQUAL_INT(0, a.current_section);
    a.set_enabled(true);
    a.on_phrase(6);
    a.on_bar(0);
    TEST_ASSERT_EQUAL_INT(2, a.current_section);
    TEST_ASSERT_EQUAL_INT(0, a.current_bar);
    TEST_ASSERT_EQUAL_INT(-1, a.pending_jump_section);
    TEST_ASSERT_EQUAL_INT(-1, a.pending_jump_bar);
}

void test_quantisation();
void test_chord_player_inversions();
void test_chord_player_octave_inversions();
void test_chord_player_keeps_held_notes();
void test_chord_type_bounds();
void test_chord_player_own_key();
void test_chord_player_plays_notes();
void test_note_tracker_extra_note_off();
void test_note_tracker_shared_note();
void test_note_tracker_changed_note();
void test_harmony_scale_tables();
void test_harmony_chord_notes();
void test_harmony_snap();
void test_harmony_setting();
void test_harmony_quantiser();
void test_harmony_pentatonic();
void test_harmony_borrowed();
void test_chord_player_borrowed();
void test_chord_player_play_mode();
void test_conductor_borrowed_chord();
void test_conductor_quantise_without_chord();
void test_conductor_chord_offsets();
void test_conductor_saves_base_chord();

int main(int /*argc*/, char** /*argv*/) {
    UNITY_BEGIN();
    RUN_TEST(test_quantisation);
    RUN_TEST(test_chord_player_inversions);
    RUN_TEST(test_chord_player_octave_inversions);
    RUN_TEST(test_chord_player_keeps_held_notes);
    RUN_TEST(test_chord_type_bounds);
    RUN_TEST(test_chord_player_own_key);
    RUN_TEST(test_chord_player_plays_notes);
    RUN_TEST(test_note_tracker_extra_note_off);
    RUN_TEST(test_note_tracker_shared_note);
    RUN_TEST(test_note_tracker_changed_note);
    RUN_TEST(test_harmony_scale_tables);
    RUN_TEST(test_harmony_chord_notes);
    RUN_TEST(test_harmony_snap);
    RUN_TEST(test_harmony_setting);
    RUN_TEST(test_harmony_quantiser);
    RUN_TEST(test_harmony_pentatonic);
    RUN_TEST(test_harmony_borrowed);
    RUN_TEST(test_chord_player_borrowed);
    RUN_TEST(test_chord_player_play_mode);
    RUN_TEST(test_conductor_borrowed_chord);
    RUN_TEST(test_conductor_quantise_without_chord);
    RUN_TEST(test_conductor_chord_offsets);
    RUN_TEST(test_conductor_saves_base_chord);
    RUN_TEST(test_on_restart_initial_state);
    RUN_TEST(test_phrase_section_waits_for_boundary_and_overrides_playlist);
    RUN_TEST(test_phrase_section_cadence_and_cancellation);
    RUN_TEST(test_first_bar_after_restart_is_zero);
    RUN_TEST(test_basic_bar_advance);
    RUN_TEST(test_advance_bar_false_stays_at_zero);
    RUN_TEST(test_section_length_triggers_playlist_advance);
    RUN_TEST(test_max_bars_override);
    RUN_TEST(test_multiple_repeats);
    RUN_TEST(test_playlist_wraparound);
    RUN_TEST(test_advance_playlist_false);
    RUN_TEST(test_pending_jump_section);
    RUN_TEST(test_pending_jump_bar);
    RUN_TEST(test_time_sig_applied_on_section_change);
    RUN_TEST(test_on_after_load_applies_time_sig);
    RUN_TEST(test_disabled_noop);
    RUN_TEST(test_all_section_names_resolve);
    RUN_TEST(test_default_playlist_no_invalid_sections);
    RUN_TEST(test_full_playlist);
    RUN_TEST(test_inactive_slot_skipped);
    RUN_TEST(test_multiple_inactive_slots_skipped);
    RUN_TEST(test_all_inactive_stays_put);
    RUN_TEST(test_restart_skips_inactive_leading_slots);
    RUN_TEST(test_current_bar_synced_after_playlist_advance);
    RUN_TEST(test_bars_per_phrase_does_not_control_advance);
    RUN_TEST(test_two_repeats_standard_section);
    RUN_TEST(test_max_bars_smaller_than_bars_per_phrase);
    RUN_TEST(test_max_bars_larger_than_section_length);
    RUN_TEST(test_loop_bar_mode_freezes_bar);
    RUN_TEST(test_mode_switch_resets_bar_count);
    RUN_TEST(test_after_load_resets_bar_count);
    RUN_TEST(test_after_load_no_phase_disruption_same_ts);
    RUN_TEST(test_after_load_reanchors_phase_on_ts_change);
    RUN_TEST(test_time_sig_applied_on_playlist_advance);
    RUN_TEST(test_time_sig_sequence_4_4_to_3_4_to_5_4);
    RUN_TEST(test_ts_phase_offset_reset_on_section_change);
    RUN_TEST(test_bar_counting_in_3_4);
    RUN_TEST(test_grid_second_round_trip);
    RUN_TEST(test_grid_borrowed_round_trip);
    return UNITY_END();
}
