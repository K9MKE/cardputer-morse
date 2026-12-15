// SPDX-License-Identifier: GPL-3.0-or-later
#include "timing.h"

#include <algorithm>

#include "morse_table.h"

namespace morse {

Timing compute_timing(const TimingParams &p) {
    const double c = std::clamp(p.char_wpm, 3.0, 80.0);
    const double s = std::clamp(p.effective_wpm, 1.0, c);
    const double dit = 1200.0 / c;

    Timing t{};
    t.dit_ms = dit;
    t.dah_ms = dit * std::clamp(p.weight, 2.0, 5.0);
    t.element_gap_ms = dit;
    t.char_gap_ms = 3.0 * dit;
    t.word_gap_ms = 7.0 * dit;

    if (s < c) {
        if (p.style == SpacingStyle::Farnsworth) {
            // ARRL "Morse Code: The Essential Language", Farnsworth timing.
            // Total extra delay per PARIS word, split 3:7 over the
            // 19 units of character and word gaps.
            const double ta_ms = 1000.0 * (60.0 * c - 37.2 * s) / (s * c);
            t.char_gap_ms = 3.0 * ta_ms / 19.0;
            t.word_gap_ms = 7.0 * ta_ms / 19.0;
        } else {
            // Wordsworth: characters and their gaps at full speed; only
            // the word gap stretches so PARIS takes 60/s seconds.
            // PARIS without its word gap is 43 units.
            t.word_gap_ms = 60000.0 / s - 43.0 * dit;
        }
    }
    t.char_gap_ms += std::max(0.0, p.extra_char_gap_ms);
    t.word_gap_ms += std::max(0.0, p.extra_word_gap_ms);
    return t;
}

std::vector<Element> render_pattern(const std::string &pattern, const Timing &t) {
    std::vector<Element> out;
    for (size_t i = 0; i < pattern.size(); ++i) {
        if (i > 0) out.push_back({false, t.element_gap_ms});
        out.push_back({true, pattern[i] == '-' ? t.dah_ms : t.dit_ms});
    }
    return out;
}

std::vector<Element> render_text(const std::string &text, const Timing &t) {
    std::vector<Element> out;
    bool pending_word_gap = false;
    for (const auto &tok : tokenize(text)) {
        if (tok == " ") {
            pending_word_gap = true;
            continue;
        }
        const char *pat = pattern_for(tok);
        if (!pat) continue;
        if (!out.empty()) out.push_back({false, pending_word_gap ? t.word_gap_ms : t.char_gap_ms});
        pending_word_gap = false;
        auto e = render_pattern(pat, t);
        out.insert(out.end(), e.begin(), e.end());
    }
    return out;
}

double total_ms(const std::vector<Element> &elems) {
    double sum = 0;
    for (const auto &e : elems) sum += e.ms;
    return sum;
}

}  // namespace morse
