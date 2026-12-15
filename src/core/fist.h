// SPDX-License-Identifier: GPL-3.0-or-later
// Fist analysis: how even your sending is. Takes the key's down and up
// times and measures dits, dahs and the three kinds of gap against the
// standard 1 : 3 (dit : dah) and 1 : 3 : 7 (element : letter : word gap).
#pragma once

#include <string>
#include <vector>

namespace morse {

struct FistStats {
    int marks = 0;                 // dits + dahs measured
    int dits = 0, dahs = 0;
    double dit_ms = 0, dah_ms = 0;  // averages
    double ratio = 0;               // dah / dit (ideal 3.0)
    double dit_spread = 0, dah_spread = 0;  // relative standard deviation (0.1 = 10%)
    double element_gap = 0, letter_gap = 0, word_gap = 0;  // in dits (ideal 1, 3, 7)
    double wpm = 0;                 // from the dit length (PARIS)
    // Histograms for a chart: marks and gaps in dit units, 0.25 dit per bin.
    std::vector<int> mark_bins, gap_bins;
    static constexpr double kBinDits = 0.25;
    // Short tips, worst first.
    std::vector<std::string> tips;
    bool enough() const { return dits >= 5 && dahs >= 5; }
};

// `edges`: alternating key changes {down, ms}. Gaps over 3 s are ignored
// (pauses in practice, not part of the sending).
struct Edge {
    bool down;
    double ms;
};
FistStats analyse_fist(const std::vector<Edge> &edges);

}  // namespace morse
