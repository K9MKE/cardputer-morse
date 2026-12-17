// SPDX-License-Identifier: GPL-3.0-or-later
// User settings, with ranges, defaults and JSON persistence.
#pragma once

#include <string>
#include <vector>

#include "keyer.h"
#include "timing.h"

namespace morse {

enum class SpeechStyle { Off, LetterName, Phonetic };

struct Settings {
    // Speed and spacing
    int char_wpm = 20;
    int effective_wpm = 12;
    SpacingStyle spacing = SpacingStyle::Farnsworth;
    int extra_char_gap_ms = 0;
    int extra_word_gap_ms = 0;
    int weight_tenths = 30;  // dah:dit ratio x10 (30 = 3.0)

    // Tone and audio
    int tone_hz = 600;
    int rise_ms = 5;
    int volume = 70;  // percent
    bool muted = false;
    int audio_buffer_ms = 0;  // output buffer; 0 = automatic
    bool sidetone = true;

    // Keyer
    KeyerMode keyer = KeyerMode::IambicB;
    bool swap_paddles = false;
    bool paddle_memory = true;
    // Keying from the built-in keyboard, on keying screens.
    // 0 off, 1 paddle on Q and P, 2 paddle on A and L, 3 straight key on Space.
    int keyboard_keying = 1;
    // Where the paddle is wired: 0 the Grove port (G14/G15), 1 a key cap on
    // the top header (G26/G23). Some CardputerZero units don't pass G14/G15
    // through to the top header, so caps use G26/G23 instead.
    int key_input = 0;

    // Log key codes and paddle edges to the log file.
    bool debug_logging = false;

    // Training
    int answer_timeout_s = 3;  // 0 = off
    int repeat_on_miss = 1;
    int koch_pass_percent = 90;
    int koch_lesson = 2;  // number of characters unlocked
    bool show_character = true;
    // New character intro: how many times it plays, and the pause between
    // plays, in tenths of a second.
    int intro_repeats = 3;
    int intro_pause_tenths = 25;
    // Offer a focus lesson on characters you are missing during drills.
    bool focus_review = true;

    // Decoder
    int decode_channel = 0;      // 0 auto, 1 left, 2 right
    int decode_squelch_db = 4;
    bool decode_log = false;     // save decoded text to ~/morse-decodes

    // Exchange practice: which programs and contests are on (bit per
    // morse::exchange_types() entry), and your station for the exchanges.
    int exchanges = 0x1F;
    std::string my_call;
    std::string my_name;
    std::string my_state;
    // Bluetooth headphones to use for output (AA:BB:CC:DD:EE:FF), or empty.
    std::string bt_addr;

    // Speech
    SpeechStyle speech = SpeechStyle::Phonetic;

    TimingParams timing_params() const;
    KeyerParams keyer_params() const;

    // Clamp every field into its allowed range.
    void sanitize();

    std::string to_json() const;
    // Unknown keys are ignored; missing keys keep their current values.
    bool from_json(const std::string &json);

    bool load(const std::string &path);
    bool save(const std::string &path) const;

    // Default location: $XDG_CONFIG_HOME/cardputer-morse/settings.json,
    // or ~/.config/cardputer-morse/settings.json.
    static std::string default_path();
};

const char *to_string(KeyerMode m);
const char *to_string(SpacingStyle s);
const char *to_string(SpeechStyle s);
const char *keyboard_keying_name(int mode);
// "Grove port" or "Key cap", and the GPIO lines (dit, dah) for each.
const char *key_input_name(int input);
void key_input_lines(int input, int &dit, int &dah);

}  // namespace morse
