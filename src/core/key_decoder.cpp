// SPDX-License-Identifier: GPL-3.0-or-later
#include "key_decoder.h"

#include <algorithm>

#include "morse_table.h"

namespace morse {

void KeyDecoder::reset(double wpm) {
    dit_ms_ = 1200.0 / std::clamp(wpm, 3.0, 80.0);
    down_ = false;
    edge_ms_ = 0.0;
    pattern_.clear();
    out_.clear();
    word_done_ = true;
}

void KeyDecoder::key(bool down, double now_ms) {
    if (down == down_) return;
    const double len = now_ms - edge_ms_;
    if (down) {
        // Key went down: the gap that just ended may close a character.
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

void KeyDecoder::poll(double now_ms) {
    if (down_) return;
    const double gap = now_ms - edge_ms_;
    if (!pattern_.empty() && gap > 2.0 * dit_ms_) finish_char();
    const double word_gap = std::max(5.0 * dit_ms_, word_gap_ms_);
    if (!word_done_ && pattern_.empty() && gap > word_gap) {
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
