// SPDX-License-Identifier: GPL-3.0-or-later
// Test bench for the audio decoder: synthetic Morse with noise, speed
// changes, hand-sent timing, frequency drift and fading, scored by
// character error rate (CER).
//
//   test_cw            run the pass/fail cases (ctest)
//   test_cw --table    also print CER against SNR
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "core/cw_decoder.h"
#include "core/timing.h"

using namespace morse;

namespace {

struct Signal {
    std::string text = "CQ CQ DE K9MKE K9MKE PSE K THE QUICK BROWN FOX JUMPS OVER THE LAZY DOG 599 5NN TU 73";
    double wpm = 20, eff_wpm = 20;
    double freq = 650;
    double snr_db = 30;     // in 2500 Hz, the usual reference bandwidth
    double jitter = 0;      // hand-sent timing spread, fraction of each element
    double drift_hz = 0;    // frequency change over the whole signal
    double qsb_depth = 0;   // fading depth, 0..1
    double qsb_hz = 0.3;
    double weight = 3.0;
    int rate = 8000;
    unsigned seed = 1;
};

std::vector<float> make(const Signal &s) {
    TimingParams tp;
    tp.char_wpm = s.wpm;
    tp.effective_wpm = std::min(s.eff_wpm, s.wpm);
    tp.weight = s.weight;
    const Timing t = compute_timing(tp);
    auto els = render_text(s.text, t);
    std::mt19937 rng(s.seed);
    std::normal_distribution<double> g(0, 1);
    for (auto &e : els) {
        if (s.jitter > 0) e.ms *= std::clamp(1 + s.jitter * g(rng), 0.4, 1.8);
    }
    const double lead = 2000, tail = 1500;
    const double total = lead + total_ms(els) + tail;
    const size_t n = static_cast<size_t>(total * s.rate / 1000);
    std::vector<float> key(n, 0.0f);
    double pos = lead;
    for (const auto &e : els) {
        if (e.on) {
            const size_t a = static_cast<size_t>(pos * s.rate / 1000), b = static_cast<size_t>((pos + e.ms) * s.rate / 1000);
            for (size_t i = a; i < b && i < n; ++i) key[i] = 1.0f;
        }
        pos += e.ms;
    }
    // 5 ms raised-cosine edges, as a real transmitter shapes them.
    const int rise = s.rate * 5 / 1000;
    std::vector<float> shaped(n, 0.0f);
    float level = 0;
    for (size_t i = 0; i < n; ++i) {
        level += key[i] > level ? 1.0f / rise : (key[i] < level ? -1.0f / rise : 0.0f);
        level = std::clamp(level, 0.0f, 1.0f);
        shaped[i] = 0.5f - 0.5f * std::cos(static_cast<float>(M_PI) * level);
    }
    const double amp = 0.3;
    // Noise sigma for the SNR in 2500 Hz: (A^2/2) / (sigma^2 * 2500 / (fs/2)).
    const double sigma = std::sqrt(amp * amp / 2 / std::pow(10, s.snr_db / 10) / (2500.0 / (s.rate / 2.0)));
    std::vector<float> out(n);
    double ph = 0;
    for (size_t i = 0; i < n; ++i) {
        const double tt = static_cast<double>(i) / s.rate;
        const double f = s.freq + s.drift_hz * (static_cast<double>(i) / n);
        ph += 2 * M_PI * f / s.rate;
        double a = amp * shaped[i];
        if (s.qsb_depth > 0) a *= 1 - s.qsb_depth * 0.5 * (1 + std::sin(2 * M_PI * s.qsb_hz * tt));
        out[i] = static_cast<float>(a * std::sin(ph) + sigma * g(rng));
    }
    return out;
}

std::string norm(const std::string &s) {
    std::string o;
    for (char c : s) {
        if (c == ' ') {
            if (!o.empty() && o.back() != ' ') o += ' ';
        } else {
            o += c;
        }
    }
    while (!o.empty() && o.back() == ' ') o.pop_back();
    while (!o.empty() && o.front() == ' ') o.erase(o.begin());
    return o;
}

double cer(const std::string &ref, const std::string &hyp) {
    const size_t n = ref.size(), m = hyp.size();
    std::vector<size_t> prev(m + 1), cur(m + 1);
    for (size_t j = 0; j <= m; ++j) prev[j] = j;
    for (size_t i = 1; i <= n; ++i) {
        cur[0] = i;
        for (size_t j = 1; j <= m; ++j) {
            cur[j] = std::min({prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (ref[i - 1] == hyp[j - 1] ? 0 : 1)});
        }
        prev.swap(cur);
    }
    return n ? static_cast<double>(prev[m]) / n : 0;
}

std::string decode(const Signal &s, CwStatus *last = nullptr) {
    auto x = make(s);
    CwDecoder d(s.rate);
    std::string out;
    for (size_t i = 0; i < x.size(); i += 256) {
        d.process(x.data() + i, std::min<size_t>(256, x.size() - i));
        out += d.take_text();
    }
    if (last) *last = d.status();
    return norm(out);
}

int failures = 0;

void check(const char *name, Signal s, double max_cer) {
    CwStatus st;
    const std::string got = decode(s, &st);
    const double e = cer(norm(s.text), got);
    const bool ok = e <= max_cer;
    if (!ok) ++failures;
    std::printf("%-34s CER %5.1f%% (max %4.1f%%)  %4.0f Hz %4.1f WPM  %s\n", name, e * 100, max_cer * 100, st.freq_hz,
                st.wpm, ok ? "ok" : "FAIL");
    if (!ok) std::printf("    got: %s\n", got.c_str());
}

}  // namespace

int main(int argc, char **argv) {
    const bool table = argc > 1 && std::strcmp(argv[1], "--table") == 0;
    Signal s;
    check("clean 20 WPM", s, 0.01);
    { Signal t = s; t.wpm = t.eff_wpm = 5; t.text = "CQ DE K9MKE K9MKE K"; check("clean 5 WPM", t, 0.06); }
    { Signal t = s; t.wpm = t.eff_wpm = 12; check("clean 12 WPM", t, 0.02); }
    { Signal t = s; t.wpm = t.eff_wpm = 35; check("clean 35 WPM", t, 0.02); }
    { Signal t = s; t.wpm = t.eff_wpm = 45; check("clean 45 WPM", t, 0.04); }
    { Signal t = s; t.wpm = 18; t.eff_wpm = 6; check("Farnsworth 18/6", t, 0.03); }
    { Signal t = s; t.weight = 3.8; check("heavy weight 3.8", t, 0.02); }
    { Signal t = s; t.jitter = 0.15; check("hand sent, 15% jitter", t, 0.04); }
    { Signal t = s; t.drift_hz = 60; check("drift 60 Hz", t, 0.02); }
    { Signal t = s; t.freq = 450; check("tone 450 Hz", t, 0.02); }
    { Signal t = s; t.freq = 1000; check("tone 1000 Hz", t, 0.02); }
    { Signal t = s; t.qsb_depth = 0.8; check("fading 80%", t, 0.04); }
    { Signal t = s; t.snr_db = 3; check("SNR +3 dB", t, 0.05); }
    { Signal t = s; t.snr_db = 0; check("SNR 0 dB", t, 0.10); }
    { Signal t = s; t.rate = 48000; check("48 kHz input", t, 0.01); }
    { Signal t = s; t.snr_db = -6; t.jitter = 0.15; check("SNR -6 dB, hand sent", t, 0.15); }
    {
        // A second, weaker station 250 Hz away must not get in.
        Signal t = s;
        t.snr_db = 10;
        auto x = make(t);
        Signal q = s;
        q.text = "TEST TEST DE W1AW W1AW QRL? TEST TEST DE W1AW W1AW";
        q.freq = 900;
        q.wpm = q.eff_wpm = 25;
        q.snr_db = 60;
        auto y = make(q);
        for (size_t i = 0; i < x.size() && i < y.size(); ++i) x[i] += 0.35f * y[i];
        CwDecoder d(t.rate);
        std::string out;
        for (size_t i = 0; i < x.size(); i += 256) {
            d.process(x.data() + i, std::min<size_t>(256, x.size() - i));
            out += d.take_text();
        }
        const double e = cer(norm(t.text), norm(out));
        const bool ok = e <= 0.03;
        if (!ok) ++failures;
        std::printf("%-34s CER %5.1f%% (max  3.0%%)  %s\n", "QRM 250 Hz away, 9 dB weaker", e * 100, ok ? "ok" : "FAIL");
        if (!ok) std::printf("    got: %s\n", norm(out).c_str());
    }
    {
        // Noise alone must not produce text.
        Signal t = s;
        t.text = "";
        t.snr_db = -100;
        std::string got = decode(t);
        const bool ok = got.size() <= 2;
        if (!ok) ++failures;
        std::printf("%-34s %zu characters  %s\n", "noise only", got.size(), ok ? "ok" : "FAIL");
    }

    if (table) {
        std::printf("\nCER against SNR (2500 Hz), 20 WPM, 15%% jitter:\n");
        for (int snr = 12; snr >= -9; snr -= 3) {
            double sum = 0;
            for (unsigned seed = 1; seed <= 4; ++seed) {
                Signal t = s;
                t.snr_db = snr;
                t.jitter = 0.15;
                t.seed = seed;
                sum += cer(norm(t.text), decode(t));
            }
            std::printf("  %+3d dB  CER %5.1f%%\n", snr, sum / 4 * 100);
        }
    }
    std::printf("%d failed\n", failures);
    return failures ? 1 : 0;
}
