// SPDX-License-Identifier: GPL-3.0-or-later
// Decodes key-down/key-up timing (from a paddle or straight key) into text.
// Adapts to the operator's speed, so it copes with hand-sent code.
#pragma once

#include <string>

namespace morse {

class KeyDecoder {
public:
    explicit KeyDecoder(double initial_wpm = 20.0) { reset(initial_wpm); }

    void reset(double wpm);

    // Smallest gap (ms) that counts as a word space. 0 (the default) lets
    // the decoder judge from the operator's keyed speed and their own
    // character spacing, which is what live keying wants.
    void set_word_gap_ms(double ms) { word_gap_ms_ = ms; }

    // Report a change of key state at time `now_ms`.
    void key(bool down, double now_ms);

    // Call regularly while the key is up; finishes a character or word once
    // the gap is long enough. Returns decoded text produced since the last
    // call to take() (also available via take()).
    void poll(double now_ms);

    // Text decoded so far and not yet taken. A word gap yields " ".
    // Unknown patterns come out as "*".
    std::string take();

    // Pattern of the character being keyed right now (".-"), for display.
    const std::string &current_pattern() const { return pattern_; }

    // Current speed estimate.
    double wpm() const { return 1200.0 / dit_ms_; }

    // Last finished character's pattern, for scoring and display.
    const std::string &last_pattern() const { return last_pattern_; }

private:
    void finish_char();
    double word_gap_threshold() const;
    void learn_gap(double dits);

    double dit_ms_ = 60.0;
    double char_gap_dits_ = 3.0;
    double word_gap_ms_ = 0.0;
    bool down_ = false;
    double edge_ms_ = 0.0;
    std::string pattern_;
    std::string last_pattern_;
    std::string out_;
    bool word_done_ = true;
    bool seen_mark_ = false;
    static constexpr int kGapWindow = 16;
    double gaps_[kGapWindow] = {};
    int gap_count_ = 0, gap_next_ = 0;
};

}  // namespace morse
