// SPDX-License-Identifier: GPL-3.0-or-later
#include "key_decoder.h"

#include <algorithm>

#include "morse_table.h"

namespace morse {

void KeyDecoder::reset(double wpm) {
    dit_ms_ = 1200.0 / std::clamp(wpm, 3.0, 80.0);
    char_gap_dits_ = 3.0;
    down_ = false;
    edge_ms_ = 0.0;
    pattern_.clear();
    out_.clear();
    word_done_ = true;
    seen_mark_ = false;
}

void KeyDecoder::key(bool down, double now_ms) {
    if (down == down_) return;
    const double len = now_ms - edge_ms_;
    if (down) {
        // Key went down. Learn the operator's character spacing (in dits,
        // so it follows speed changes) from each gap longer than an element
        // gap. Gaps taken as word spaces count less, so standard spacing
        // stays near 3 dits while wide Farnsworth spacing is picked up after
        // a few characters. Pauses of over 60 dits are just breaks.
        const double dits = len / dit_ms_;
        if (seen_mark_ && dits > 2.0 && dits < 60.0) {
            const double w = len <= word_gap_threshold() ? 0.2 : 0.1;
            char_gap_dits_ = std::clamp((1.0 - w) * char_gap_dits_ + w * dits, 2.5, 30.0);
        }
        // The gap that just ended may close a character.
        poll(now_ms);
    } else {
        // Key went up: classify the mark. Ignore glitches under 1/4 dit.
        if (len >= dit_ms_ * 0.25) {
            const bool is_dah = len > 2.0 * dit_ms_;
            pattern_.push_back(is_dah ? '-' : '.');
            // Track speed: a dit is one unit, a dah three.
            const double unit = is_dah ? len / 3.0 : len;
            dit_ms_ = std::clamp(0.8 * dit_ms_ + 0.2 * unit, 1200.0 / 80.0, 1200.0 / 3.0);
            word_done_ = false;
            seen_mark_ = true;
        }
    }
    down_ = down;
    edge_ms_ = now_ms;
}

void KeyDecoder::finish_char() {
    if (pattern_.empty()) return;
    const Code *c = code_for_pattern(pattern_);
    out_ += c ? c->symbol : "*";
    last_pattern_ = pattern_;
    pattern_.clear();
}

double KeyDecoder::word_gap_threshold() const {
    // Halfway between a character gap and a word gap. Standard spacing is
    // 3 and 7 units, Farnsworth stretches both in the same 3:7 ratio, so
    // the midpoint is 5/3 of the operator's own character gap, and never
    // less than 5 dits at their keyed speed.
    return std::max({5.0 * dit_ms_, char_gap_dits_ * dit_ms_ * 5.0 / 3.0, word_gap_ms_});
}

void KeyDecoder::poll(double now_ms) {
    if (down_) return;
    const double gap = now_ms - edge_ms_;
    if (!pattern_.empty() && gap > 2.0 * dit_ms_) finish_char();
    if (!word_done_ && pattern_.empty() && gap > word_gap_threshold()) {
        out_ += " ";
        word_done_ = true;
    }
}

std::string KeyDecoder::take() {
    std::string s;
    s.swap(out_);
    return s;
}

}  // namespace morse
