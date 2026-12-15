// SPDX-License-Identifier: GPL-3.0-or-later
// Morse timing: speeds, Farnsworth and Wordsworth spacing, weight.
#pragma once

#include <string>
#include <vector>

namespace morse {

enum class SpacingStyle { Farnsworth, Wordsworth };

struct TimingParams {
    double char_wpm = 20.0;       // speed of the characters themselves
    double effective_wpm = 12.0;  // overall speed; <= char_wpm
    SpacingStyle style = SpacingStyle::Farnsworth;
    double weight = 3.0;          // dah length in dits
    double extra_char_gap_ms = 0.0;
    double extra_word_gap_ms = 0.0;
};

// Durations in milliseconds derived from TimingParams (PARIS standard,
// ARRL Farnsworth formula).
struct Timing {
    double dit_ms;
    double dah_ms;
    double element_gap_ms;  // between dits and dahs inside a character
    double char_gap_ms;     // between characters
    double word_gap_ms;     // between words
};

Timing compute_timing(const TimingParams &p);

// One tone or one silence.
struct Element {
    bool on;
    double ms;
};

// Turn text into a list of tone and silence durations. Unknown characters
// are skipped. The list starts with a tone and ends with a tone (no
// trailing silence), so callers decide what comes after.
std::vector<Element> render_text(const std::string &text, const Timing &t);

// Same, for a single dot-dash pattern.
std::vector<Element> render_pattern(const std::string &pattern, const Timing &t);

// Total length of an element list.
double total_ms(const std::vector<Element> &elems);

}  // namespace morse
