// SPDX-License-Identifier: GPL-3.0-or-later
#include "key_decoder.h"

#include <algorithm>
#include <cmath>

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
    gap_count_ = 0;
    gap_next_ = 0;
}

void KeyDecoder::key(bool down, double now_ms) {
    if (down == down_) return;
    const double len = now_ms - edge_ms_;
    if (down) {
        // Key went down: the gap that just ended (in dits, so it follows
        // speed changes) helps learn the operator's spacing.
        const double dits = len / dit_ms_;
        if (seen_mark_ && dits > 2.0 && dits < 60.0) learn_gap(dits);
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

void KeyDecoder::learn_gap(double dits) {
    // Keep the last few gaps longer than an element gap. Once they fall
    // into two groups (the longest at least 1.8 times the shortest, and
    // each group seen at least twice), the shorter group is the character gap, whatever its size: 3 dits for
    // standard spacing, much more for Farnsworth. Until then (all gaps alike,
    // which can't tell "E E E" from wide-spaced "EEE") keep the estimate,
    // which starts at standard spacing.
    gaps_[gap_next_] = dits;
    gap_next_ = (gap_next_ + 1) % kGapWindow;
    if (gap_count_ < kGapWindow) ++gap_count_;
    if (gap_count_ < 4) return;
    double lo = gaps_[0], hi = gaps_[0];
    for (int i = 1; i < gap_count_; ++i) {
        lo = std::min(lo, gaps_[i]);
        hi = std::max(hi, gaps_[i]);
    }
    if (hi < 1.8 * lo) {
        // All alike. Eight letter gaps in a row with no word gap would be a
        // nine-letter word, so a full window of alike gaps is taken as
        // standard spacing (they are word gaps, or letter gaps already
        // under 5 dits). This undoes a wrong estimate after a pause.
        if (gap_count_ == kGapWindow && lo > char_gap_dits_ * 1.5) char_gap_dits_ = 3.0;
        return;
    }
    const double split = std::sqrt(lo * hi);
    double sum = 0.0;
    int n = 0;
    for (int i = 0; i < gap_count_; ++i) {
        if (gaps_[i] < split) {
            sum += gaps_[i];
            ++n;
        }
    }
    // Both groups must recur: a single long pause is a pause, not spacing.
    if (n > 0 && gap_count_ - n >= 2) char_gap_dits_ = std::clamp(sum / n, 2.5, 30.0);
}

double KeyDecoder::word_gap_threshold() const {
    // Halfway between a character gap and a word gap. Standard spacing is
    // 3 and 7 units, Farnsworth stretches both in the same 3:7 ratio, so
    // the midpoint is 5/3 of the operator's own character gap, and never
    // less than 5 dits at their keyed speed.
    // A hint from the settings (drills) is taken as given, as before.
    if (word_gap_ms_ > 0.0) return std::max(5.0 * dit_ms_, word_gap_ms_);
    return std::max(5.0 * dit_ms_, char_gap_dits_ * dit_ms_ * 5.0 / 3.0);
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
