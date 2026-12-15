// SPDX-License-Identifier: GPL-3.0-or-later
#include "fist.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace morse {

namespace {

double mean(const std::vector<double> &v) {
    double s = 0;
    for (double x : v) s += x;
    return v.empty() ? 0 : s / static_cast<double>(v.size());
}

double spread(const std::vector<double> &v) {
    if (v.size() < 2) return 0;
    const double m = mean(v);
    double s = 0;
    for (double x : v) s += (x - m) * (x - m);
    return m > 0 ? std::sqrt(s / static_cast<double>(v.size() - 1)) / m : 0;
}

// Split lengths into short and long with 1-D two-means.
double split_point(std::vector<double> v) {
    std::sort(v.begin(), v.end());
    double a = v.front(), b = v.back();
    for (int it = 0; it < 20; ++it) {
        const double cut = (a + b) / 2;
        std::vector<double> lo, hi;
        for (double x : v) (x < cut ? lo : hi).push_back(x);
        if (lo.empty() || hi.empty()) break;
        a = mean(lo);
        b = mean(hi);
    }
    return (a + b) / 2;
}

std::string fmt(const char *f, double x) {
    char b[96];
    std::snprintf(b, sizeof(b), f, x);
    return b;
}

}  // namespace

FistStats analyse_fist(const std::vector<Edge> &edges) {
    FistStats st;
    std::vector<double> marks, gaps;
    for (size_t i = 1; i < edges.size(); ++i) {
        const double d = edges[i].ms - edges[i - 1].ms;
        if (d <= 5 || d > 3000) continue;  // bounce, or a pause
        if (edges[i - 1].down && !edges[i].down) marks.push_back(d);
        if (!edges[i - 1].down && edges[i].down) gaps.push_back(d);
    }
    st.marks = static_cast<int>(marks.size());
    if (marks.size() < 4) return st;

    const double cut = split_point(marks);
    std::vector<double> dits, dahs;
    for (double m : marks) (m < cut ? dits : dahs).push_back(m);
    // All one kind (a run of E or T): call them dits unless they are long.
    if (dahs.empty() || dits.empty() || mean(dahs) / std::max(1.0, mean(dits)) < 1.6) {
        dits = marks;
        dahs.clear();
    }
    st.dits = static_cast<int>(dits.size());
    st.dahs = static_cast<int>(dahs.size());
    st.dit_ms = mean(dits);
    st.dah_ms = mean(dahs);
    st.ratio = st.dah_ms > 0 && st.dit_ms > 0 ? st.dah_ms / st.dit_ms : 0;
    st.dit_spread = spread(dits);
    st.dah_spread = spread(dahs);
    const double dit = st.dah_ms > 0 ? (st.dit_ms + st.dah_ms / 3.0) / 2.0 : st.dit_ms;  // best unit estimate
    st.wpm = dit > 0 ? 1200.0 / dit : 0;

    std::vector<double> eg, lg, wg;
    for (double g : gaps) {
        const double u = g / dit;
        (u < 2.0 ? eg : u < 5.0 ? lg : wg).push_back(u);
    }
    st.element_gap = mean(eg);
    st.letter_gap = mean(lg);
    st.word_gap = mean(wg);

    const int bins = 24;
    st.mark_bins.assign(bins, 0);
    st.gap_bins.assign(bins, 0);
    for (double m : marks) st.mark_bins[std::min(bins - 1, static_cast<int>(m / dit / FistStats::kBinDits))]++;
    for (double g : gaps) {
        const int b = static_cast<int>(g / dit / FistStats::kBinDits);
        if (b < bins) st.gap_bins[b]++;
    }

    // Tips, biggest problem first.
    std::vector<std::pair<double, std::string>> t;
    if (st.ratio > 0 && std::fabs(st.ratio - 3.0) > 0.4) {
        t.push_back({std::fabs(st.ratio - 3.0),
                     fmt(st.ratio < 3.0 ? "Dahs are short (%.1f : 1). Hold them longer." : "Dahs are long (%.1f : 1). Shorten them.",
                         st.ratio)});
    }
    if (st.dit_spread > 0.2) t.push_back({st.dit_spread * 4, fmt("Dits vary by %.0f%%. Keep them even.", st.dit_spread * 100)});
    if (st.dah_spread > 0.2) t.push_back({st.dah_spread * 4, fmt("Dahs vary by %.0f%%. Keep them even.", st.dah_spread * 100)});
    if (!lg.empty() && std::fabs(st.letter_gap - 3.0) > 0.7) {
        t.push_back({std::fabs(st.letter_gap - 3.0) / 1.5,
                     fmt(st.letter_gap < 3.0 ? "Letters run together (gap %.1f dits, aim for 3)."
                                             : "Gaps between letters are long (%.1f dits, aim for 3).",
                         st.letter_gap)});
    }
    if (!eg.empty() && std::fabs(st.element_gap - 1.0) > 0.35) {
        t.push_back({std::fabs(st.element_gap - 1.0) * 2,
                     fmt("Gaps inside letters are %.1f dits; aim for 1.", st.element_gap)});
    }
    if (!wg.empty() && std::fabs(st.word_gap - 7.0) > 2.0) {
        t.push_back({std::fabs(st.word_gap - 7.0) / 3,
                     fmt(st.word_gap < 7.0 ? "Words run together (gap %.1f dits, aim for 7)."
                                           : "Gaps between words are long (%.1f dits, aim for 7).",
                         st.word_gap)});
    }
    std::stable_sort(t.begin(), t.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (auto &x : t) st.tips.push_back(x.second);
    if (st.tips.empty() && st.enough()) st.tips.push_back("Nice even fist. Try a little faster.");
    return st;
}

}  // namespace morse
