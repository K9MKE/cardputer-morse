// SPDX-License-Identifier: GPL-3.0-or-later
// The sound engine. It owns the tone synthesizer, the keyer and the key
// decoder, and is driven by the audio backend's render callback, so keying
// timing is sample-accurate and independent of the UI frame rate.
//
// Thread model: render() runs on the audio thread. Everything else is
// called from the UI thread. Paddle state may be set from any thread.
#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

#include "clips.h"
#include "key_decoder.h"
#include "keyer.h"
#include "settings.h"
#include "timing.h"
#include "tone.h"

namespace morse {

class AudioEngine {
public:
    explicit AudioEngine(int sample_rate = 48000);

    // Apply tone, timing and keyer settings. Safe to call any time.
    void apply(const Settings &s);

    // ---- Playback (the app sending Morse to you) ----
    // Queue text to play. Characters play back to back with normal spacing.
    void play_text(const std::string &text);
    // Queue text as another station: its own tone (Hz offset from yours)
    // and a speed offset in WPM, for QSOs with two sides.
    void play_text_as(const std::string &text, int hz_offset, int wpm_offset);
    // Queue text at `wpm` with no extra spacing (Farnsworth off).
    void play_text_at(const std::string &text, double wpm);
    // Queue text word by word as another station at its own speeds, with
    // marker first_marker + i before word i, so a screen can show each
    // word as it is sent.
    void play_words_as(const std::string &text, int hz_offset, double char_wpm, double effective_wpm,
                       int first_marker);
    void play_elements(const std::vector<Element> &elems, double hz = 0.0);
    // Queue a marker. last_marker() returns the latest marker reached, so
    // a screen can follow what is playing (read-along). -1 after stop.
    void play_marker(int id);
    int last_marker() const { return marker_.load(); }
    // Insert silence into the playback queue.
    void play_silence(double ms);
    // Queue a voice clip (already at the engine's sample rate).
    void play_clip(PcmPtr clip);
    void stop_playback();
    bool playing() const { return playing_.load(); }

    // ---- Keying (you sending Morse) ----
    // Paddle contacts: left = tip (dit), right = ring (dah).
    void set_paddles(bool left, bool right) {
        left_.store(left);
        right_.store(right);
    }
    // A straight key input that bypasses the keyer (keyboard Space).
    void set_straight(bool down) { straight_.store(down); }
    // Text decoded from your keying since the last call.
    std::string take_decoded();
    // Pattern of the character being keyed right now.
    std::string current_pattern();
    double keyed_wpm();
    // Clear the decoder. With spacing_from_settings, a word gap is judged
    // against the Farnsworth/effective spacing in Settings (for drills);
    // without, against the operator's own keyed speed and spacing.
    void reset_decoder(bool spacing_from_settings = true);
    // Key down/up changes since the last call (time in engine ms), for
    // fist analysis. Up to the last 4000 are kept.
    struct KeyEdge {
        bool down;
        double ms;
    };
    std::vector<KeyEdge> take_key_edges();

    // Fill `out` with `frames` mono int16 samples. Audio thread only.
    void render(int16_t *out, size_t frames);

    int sample_rate() const { return sample_rate_; }
    // Milliseconds of audio rendered so far (the engine's clock).
    double now_ms() const { return now_ms_.load(); }

private:
    int sample_rate_;
    std::atomic<double> now_ms_{0.0};
    std::atomic<bool> left_{false}, right_{false}, straight_{false};
    std::atomic<bool> playing_{false};
    std::atomic<int> marker_{-1};

    std::mutex mu_;  // guards everything below
    ToneSynth synth_;
    Keyer keyer_;
    void apply_word_gap_hint();
    bool spacing_from_settings_ = true;
    KeyDecoder decoder_;
    bool sidetone_ = true;
    double char_wpm_ = 20.0;
    TimingParams timing_;
    struct Item {
        bool on;
        double ms;
        PcmPtr clip;  // set for voice clips; `on` and `ms` unused then
        double hz = 0.0;   // tone for this element; 0 = the usual tone
        int marker = -1;   // >= 0: a read-along marker, no sound
    };
    double base_hz_ = 600.0;
    std::deque<Item> queue_;
    double element_left_ms_ = 0.0;
    bool element_on_ = false;
    bool in_element_ = false;
    PcmPtr clip_;
    size_t clip_pos_ = 0;
    double clip_gain_ = 0.7;
    bool last_key_ = false;
    std::string decoded_;
    std::vector<KeyEdge> edges_;
    uint32_t dither_ = 22222u;
};

}  // namespace morse
