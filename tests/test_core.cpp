// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for the Morse engine. No framework needed: run the binary,
// it prints failures and exits non-zero if any check fails.
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <sstream>
#include <random>
#include <string>
#include <unistd.h>
#include <vector>

#include "core/audio_engine.h"
#include "core/audio_problem.h"
#include "core/clips.h"
#include "core/trainer.h"
#include "core/text_source.h"
#include "core/exchange.h"
#include "core/qso_sim.h"
#include "core/bluetooth.h"
#include "core/pota.h"
#include "core/fist.h"
#include "core/custom_lists.h"
#include <fstream>
#include <map>
#include "core/key_decoder.h"
#include "core/keyer.h"
#include "core/koch.h"
#include "core/morse_table.h"
#include "core/settings.h"
#include "core/timing.h"
#include "core/tone.h"

using namespace morse;

static int g_failed = 0, g_checks = 0;
#define CHECK(cond)                                                     \
    do {                                                                \
        ++g_checks;                                                     \
        if (!(cond)) {                                                  \
            ++g_failed;                                                 \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                               \
    } while (0)
#define CHECK_NEAR(a, b, tol) CHECK(std::fabs((a) - (b)) <= (tol))
#define CHECK_EQ_STR(a, b)                                                                     \
    do {                                                                                       \
        ++g_checks;                                                                            \
        std::string _a = (a), _b = (b);                                                        \
        if (_a != _b) {                                                                        \
            ++g_failed;                                                                        \
            std::printf("FAIL %s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, _a.c_str(), _b.c_str()); \
        }                                                                                      \
    } while (0)

// Feed elements into a decoder as key events, then let a long gap pass.
static std::string trim(std::string s) {
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

static std::string decode_elements(const std::vector<Element> &el, double wpm,
                                   double word_gap_ms = 0) {
    KeyDecoder d(wpm);
    d.set_word_gap_ms(word_gap_ms);
    double t = 1000.0;
    for (const auto &e : el) {
        d.key(e.on, t);
        t += e.ms;
    }
    d.key(false, t);
    d.poll(t + 5000);
    return trim(d.take());
}

// Run a keyer with a paddle script; returns the decoded text.
static std::string run_keyer(KeyerMode mode, double wpm,
                             const std::function<void(double, bool &, bool &)> &paddles,
                             double duration_ms) {
    Settings s;
    s.char_wpm = static_cast<int>(wpm);
    s.keyer = mode;
    Keyer k;
    k.set_params(s.keyer_params());
    KeyDecoder d(wpm);
    bool last = false;
    for (double t = 0; t < duration_ms; t += 0.5) {
        bool l = false, r = false;
        paddles(t, l, r);
        bool key = k.update(t, l, r);
        if (key != last) {
            d.key(key, t);
            last = key;
        }
        d.poll(t);
    }
    d.poll(duration_ms + 5000);
    return trim(d.take());
}

static void test_table() {
    CHECK_EQ_STR(pattern_for("a"), ".-");
    CHECK_EQ_STR(pattern_for("<AR>"), ".-.-.");
    CHECK(pattern_for("~") == nullptr);
    CHECK_EQ_STR(code_for_pattern("-.-")->symbol, "K");
    // "+" and <AR> share a pattern; lookup returns the punctuation mark.
    CHECK_EQ_STR(code_for_pattern(".-.-.")->symbol, "+");
    auto t = tokenize(" cq  de <ar> ");
    CHECK(t.size() == 7);
    CHECK_EQ_STR(t[0], "C");
    CHECK_EQ_STR(t[2], " ");
    CHECK_EQ_STR(t[6], "<AR>");
    // Every pattern is unique except the documented prosign aliases.
    for (const auto &c : table()) CHECK(code_for_symbol(c.symbol) == &c);
}

static void test_timing() {
    TimingParams p;
    p.char_wpm = 20;
    p.effective_wpm = 20;
    Timing t = compute_timing(p);
    CHECK_NEAR(t.dit_ms, 60.0, 1e-9);
    CHECK_NEAR(t.dah_ms, 180.0, 1e-9);
    CHECK_NEAR(t.char_gap_ms, 180.0, 1e-9);
    CHECK_NEAR(t.word_gap_ms, 420.0, 1e-9);

    // "PARIS " should take exactly 60/wpm seconds at the effective speed.
    for (auto style : {SpacingStyle::Farnsworth, SpacingStyle::Wordsworth}) {
        for (double s : {5.0, 10.0, 12.0, 18.0}) {
            p.char_wpm = 20;
            p.effective_wpm = s;
            p.style = style;
            t = compute_timing(p);
            double paris = total_ms(render_text("PARIS", t)) + t.word_gap_ms;
            CHECK_NEAR(paris, 60000.0 / s, 60000.0 / s * 0.01);
        }
    }
    // Wordsworth keeps character gaps at full speed.
    p.style = SpacingStyle::Wordsworth;
    p.effective_wpm = 10;
    CHECK_NEAR(compute_timing(p).char_gap_ms, 180.0, 1e-9);

    // Extra gaps add on top.
    p = TimingParams{};
    p.char_wpm = p.effective_wpm = 20;
    p.extra_char_gap_ms = 100;
    p.extra_word_gap_ms = 500;
    t = compute_timing(p);
    CHECK_NEAR(t.char_gap_ms, 280.0, 1e-9);
    CHECK_NEAR(t.word_gap_ms, 920.0, 1e-9);

    // Weight changes only the dah.
    p = TimingParams{};
    p.weight = 3.5;
    CHECK_NEAR(compute_timing(p).dah_ms, 210.0, 1e-9);

    // Render: "EE" = tone, char gap, tone.
    p = TimingParams{};
    p.char_wpm = p.effective_wpm = 20;
    auto el = render_text("E E", compute_timing(p));
    CHECK(el.size() == 3);
    CHECK_NEAR(el[1].ms, 420.0, 1e-9);
}

static void test_decoder() {
    TimingParams p;
    p.char_wpm = p.effective_wpm = 20;
    Timing t = compute_timing(p);
    CHECK_EQ_STR(decode_elements(render_text("PARIS", t), 20), "PARIS");
    CHECK_EQ_STR(decode_elements(render_text("CQ DE K9MKE", t), 20), "CQ DE K9MKE");
    // Starts at 15 WPM, adapts to 30 WPM sending.
    p.char_wpm = p.effective_wpm = 30;
    t = compute_timing(p);
    {
        std::string out = decode_elements(render_text("TEST TEST TEST", t), 15);
        CHECK(out.size() >= 9);
        CHECK_EQ_STR(out.substr(out.size() - 9), "TEST TEST");
    }
    // Farnsworth spacing still decodes with words split correctly.
    p.char_wpm = 20;
    p.effective_wpm = 8;
    t = compute_timing(p);
    // With a hint from the settings it is right from the first word.
    CHECK_EQ_STR(decode_elements(render_text("HI OM", t), 20, (t.char_gap_ms + t.word_gap_ms) / 2), "HI OM");
    // Repeated short words at standard spacing, polled continuously as on
    // the device: word gaps must not creep into the character-gap estimate.
    {
        TimingParams p20;
        p20.char_wpm = p20.effective_wpm = 20;
        KeyDecoder d(20);
        double now = 1000.0;
        std::string out;
        for (const auto &el : render_text("E E E E E E E E E E E E", compute_timing(p20))) {
            d.key(el.on, now);
            for (double end = now + el.ms; now < end; now += 1.0) d.poll(now);
        }
        d.key(false, now);
        d.poll(now + 5000);
        CHECK_EQ_STR(trim(d.take()), "E E E E E E E E E E E E");
    }
    // A settings hint stays in charge: 20 WPM with a 100 ms extra letter
    // gap (letter 280 ms, word 420 ms, hint 350 ms).
    {
        TimingParams xp;
        xp.char_wpm = xp.effective_wpm = 20;
        xp.extra_char_gap_ms = 100;
        const Timing xt = compute_timing(xp);
        KeyDecoder d(20);
        d.set_word_gap_ms((xt.char_gap_ms + xt.word_gap_ms) / 2.0);
        double now = 1000.0;
        for (const auto &el : render_text("PARIS PARIS PARIS PARIS", xt)) {
            d.key(el.on, now);
            for (double end = now + el.ms; now < end; now += 1.0) d.poll(now);
        }
        d.key(false, now);
        d.poll(now + 5000);
        CHECK_EQ_STR(trim(d.take()), "PARIS PARIS PARIS PARIS");
    }
    // Free keying: a single long pause among words doesn't change the
    // spacing it has learned.
    {
        auto key_with_pause = [](const std::string &text, size_t pause_after_word) {
            TimingParams p20;
            p20.char_wpm = p20.effective_wpm = 20;
            const Timing t20 = compute_timing(p20);
            KeyDecoder d(20);
            double now = 1000.0;
            size_t word = 0;
            for (const auto &w : tokenize(text)) {
                if (w == " ") {
                    // The letter gap is already in; make it up to a word gap.
                    const double extra = (++word == pause_after_word ? 1000.0 : t20.word_gap_ms) - t20.char_gap_ms;
                    for (double end = now + extra; now < end; now += 1.0) d.poll(now);
                    continue;
                }
                const auto els = render_pattern(pattern_for(w), t20);
                for (const auto &el : els) {
                    d.key(el.on, now);
                    for (double end = now + el.ms; now < end; now += 1.0) d.poll(now);
                }
                d.key(false, now);
                for (double end = now + t20.char_gap_ms; now < end; now += 1.0) d.poll(now);
            }
            d.poll(now + 5000);
            return trim(d.take());
        };
        CHECK_EQ_STR(key_with_pause("E E E E E E E E E E E E E E", 4), "E E E E E E E E E E E E E E");
        CHECK_EQ_STR(key_with_pause("PARIS PARIS PARIS PARIS PARIS", 2), "PARIS PARIS PARIS PARIS PARIS");
    }
    // Free keying (no hint) with wide Farnsworth 20/12 spacing: after a few
    // gaps it learns that the long letter gaps are letter gaps.
    {
        TimingParams fw;
        fw.char_wpm = 20;
        fw.effective_wpm = 12;
        KeyDecoder d(20);
        double now = 1000.0;
        for (const auto &el : render_text("EE EE EE EE EE EE EE EE", compute_timing(fw))) {
            d.key(el.on, now);
            for (double end = now + el.ms; now < end; now += 1.0) d.poll(now);
        }
        d.key(false, now);
        d.poll(now + 5000);
        const std::string out = trim(d.take());
        CHECK(out.size() >= 14);
        CHECK_EQ_STR(out.substr(out.size() - 14), "EE EE EE EE EE");
    }
    // After learning 20/12 Farnsworth, one short (standard) letter gap
    // doesn't pull the threshold down.
    {
        TimingParams fw;
        fw.char_wpm = 20;
        fw.effective_wpm = 12;
        const Timing ft = compute_timing(fw);
        KeyDecoder d(20);
        double now = 1000.0;
        auto run = [&](const std::vector<Element> &els) {
            for (const auto &el : els) {
                d.key(el.on, now);
                for (double end = now + el.ms; now < end; now += 1.0) d.poll(now);
            }
        };
        run(render_text("EE EE EE EE EE", ft));
        // One letter gap of 180 ms, then wide spacing again.
        d.key(false, now);
        for (double end = now + ft.word_gap_ms; now < end; now += 1.0) d.poll(now);
        TimingParams tight;
        tight.effective_wpm = 20;
        run(render_text("EE", compute_timing(tight)));  // one 180 ms letter gap
        d.key(false, now);
        for (double end = now + ft.word_gap_ms; now < end; now += 1.0) d.poll(now);
        run(render_text("EE EE EE", ft));
        d.key(false, now);
        d.poll(now + 5000);
        const std::string out = trim(d.take());
        CHECK(out.size() >= 8);
        CHECK_EQ_STR(out.substr(out.size() - 8), "EE EE EE");
    }
    // Long words (eight letters, so few word gaps) at 20/12 Farnsworth.
    {
        TimingParams fw;
        fw.char_wpm = 20;
        fw.effective_wpm = 12;
        KeyDecoder d(20);
        double now = 1000.0;
        for (const auto &el : render_text("LANGUAGE LANGUAGE LANGUAGE LANGUAGE LANGUAGE", compute_timing(fw))) {
            d.key(el.on, now);
            for (double end = now + el.ms; now < end; now += 1.0) d.poll(now);
        }
        d.key(false, now);
        d.poll(now + 5000);
        const std::string out = trim(d.take());
        CHECK(out.size() >= 17);
        CHECK_EQ_STR(out.substr(out.size() - 17), "LANGUAGE LANGUAGE");
    }
    // Free keying: standard spacing keyed while the settings use
    // Farnsworth 20/12 gives a space at a normal 7-dit word gap. Drills
    // (spacing from settings) still take Farnsworth letter gaps as letters.
    {
        auto key_into = [](AudioEngine &e, const std::vector<Element> &els) {
            std::vector<int16_t> buf(8);  // 1 ms at 8 kHz
            for (const auto &el : els) {
                e.set_straight(el.on);
                for (double ms = 0; ms < el.ms; ms += 1.0) e.render(buf.data(), buf.size());
            }
            e.set_straight(false);
            for (int i = 0; i < 3000; ++i) e.render(buf.data(), buf.size());
            return trim(e.take_decoded());
        };
        Settings s;  // 20/12 Farnsworth
        TimingParams std20;
        std20.char_wpm = std20.effective_wpm = 20;
        AudioEngine free_keying(8000);
        free_keying.apply(s);
        free_keying.reset_decoder(false);
        CHECK_EQ_STR(key_into(free_keying, render_text("CQ DE K9MKE", compute_timing(std20))), "CQ DE K9MKE");
        AudioEngine drill(8000);
        drill.apply(s);
        drill.reset_decoder();
        CHECK_EQ_STR(key_into(drill, render_text("CQ DE K9MKE", compute_timing(s.timing_params()))), "CQ DE K9MKE");
    }
    // Unknown pattern.
    std::vector<Element> bad = {{true, 60}, {false, 60}, {true, 180}, {false, 60},
                                {true, 180}, {false, 60}, {true, 180}, {false, 60},
                                {true, 180}, {false, 60}, {true, 60}, {false, 60}, {true, 60}};
    CHECK_EQ_STR(decode_elements(bad, 20), "*");
}

static void test_keyer() {
    // Holding the dit paddle sends dits: 300 ms at 20 WPM = 3 dits.
    auto dits = run_keyer(KeyerMode::IambicB, 20, [](double t, bool &l, bool &) { l = t < 300; }, 2000);
    CHECK_EQ_STR(dits, "S");
    // Holding dah for 700 ms at 20 WPM = 3 dahs (each 240 ms incl. gap).
    auto dahs = run_keyer(KeyerMode::IambicB, 20, [](double t, bool &, bool &r) { r = t < 700; }, 2000);
    CHECK_EQ_STR(dahs, "O");
    // Squeeze both from the start for 230 ms: dit then dah = "A".
    auto sq = run_keyer(KeyerMode::IambicA, 20, [](double t, bool &l, bool &r) { l = r = t < 230; }, 2000);
    CHECK_EQ_STR(sq, "A");
    // Brief squeeze released during the first dit:
    // Mode A sends just the dit, Mode B adds the dah.
    auto brief = [](double t, bool &l, bool &r) {
        l = t < 40;
        r = t >= 10 && t < 40;
    };
    CHECK_EQ_STR(run_keyer(KeyerMode::IambicA, 20, brief, 2000), "E");
    CHECK_EQ_STR(run_keyer(KeyerMode::IambicB, 20, brief, 2000), "A");
    // Iambic C: dah held, tap dit during the dah -> dah dit = "N".
    auto tap = [](double t, bool &l, bool &r) {
        r = t < 150;
        l = t >= 50 && t < 80;
    };
    CHECK_EQ_STR(run_keyer(KeyerMode::IambicB, 20, tap, 2000), "N");
    // Ultimatic: hold dit, then also dah -> dah repeats while both held.
    auto ult = [](double t, bool &l, bool &r) {
        l = t < 800;
        r = t >= 100 && t < 800;
    };
    CHECK_EQ_STR(run_keyer(KeyerMode::Ultimatic, 20, ult, 2000), "J");  // .---
    // Straight key follows the contact.
    Keyer k;
    KeyerParams kp;
    kp.mode = KeyerMode::Straight;
    k.set_params(kp);
    CHECK(k.update(0, true, false));
    CHECK(!k.update(1, false, false));
    // Swapped paddles: holding left now sends dahs.
    Settings s;
    s.swap_paddles = true;
    Keyer ks;
    ks.set_params(s.keyer_params());
    KeyDecoder d(20);
    bool last = false;
    for (double t = 0; t < 2000; t += 0.5) {
        bool key = ks.update(t, t < 200, false);
        if (key != last) d.key(key, t), last = key;
        d.poll(t);
    }
    d.poll(9000);
    CHECK_EQ_STR(trim(d.take()), "T");
}

static void test_settings() {
    Settings a;
    a.char_wpm = 28;
    a.effective_wpm = 15;
    a.keyer = KeyerMode::Ultimatic;
    a.spacing = SpacingStyle::Wordsworth;
    a.swap_paddles = true;
    a.key_input = 1;
    a.speech = SpeechStyle::LetterName;
    Settings b;
    CHECK(b.from_json(a.to_json()));
    CHECK(b.char_wpm == 28);
    CHECK(b.effective_wpm == 15);
    CHECK(b.keyer == KeyerMode::Ultimatic);
    CHECK(b.spacing == SpacingStyle::Wordsworth);
    CHECK(b.swap_paddles);
    CHECK(b.key_input == 1);
    CHECK(b.speech == SpeechStyle::LetterName);
    Settings c;
    CHECK(c.from_json("{\"char_wpm\": 999, \"effective_wpm\": 50, \"bogus\": 3}"));
    CHECK(c.char_wpm == 60);
    CHECK(c.effective_wpm == 50);
    CHECK(!c.from_json("not json"));
}

static void test_koch() {
    CHECK(koch_lcwo().chars.size() == 41);
    auto two = koch_chars(koch_lcwo(), 1);
    CHECK(two.size() == 2);
    CHECK_EQ_STR(two[0], "K");
    CHECK_EQ_STR(two[1], "M");
    for (const auto &c : koch_lcwo().chars) CHECK(pattern_for(c) != nullptr);
}

static void test_tone() {
    ToneSynth s(48000);
    s.set_rise_ms(5);
    s.set_volume(1.0);
    std::vector<int16_t> buf(48000 / 10, 0);
    s.set_keyed(true);
    s.render_add(buf.data(), buf.size());
    // The first sample is close to silent (no click), full level later.
    CHECK(std::abs(buf[1]) < 100);
    int peak = 0;
    for (size_t i = 2400; i < buf.size(); ++i) peak = std::max(peak, std::abs(static_cast<int>(buf[i])));
    CHECK(peak > 30000);
    // After key-up, the tail fades out within the rise time.
    std::fill(buf.begin(), buf.end(), 0);
    s.set_keyed(false);
    s.render_add(buf.data(), buf.size());
    CHECK(std::abs(buf[buf.size() - 1]) == 0);
    CHECK(!s.sounding());
}

static void test_engine() {
    AudioEngine e(48000);
    Settings s;
    e.apply(s);
    e.play_text("E");
    CHECK(e.playing());
    std::vector<int16_t> buf(480);
    long energy = 0;
    for (int i = 0; i < 30; ++i) {  // 300 ms
        e.render(buf.data(), buf.size());
        for (auto v : buf) energy += std::abs(v);
    }
    CHECK(energy > 0);
    CHECK(!e.playing());
    CHECK_NEAR(e.now_ms(), 300.0, 0.01);

    // Keying through the engine decodes.
    e.reset_decoder();
    for (int i = 0; i < 200; ++i) {  // 2 s
        e.set_paddles(i < 20, false);  // 200 ms of dit paddle
        e.render(buf.data(), buf.size());
    }
    CHECK_EQ_STR(e.take_decoded(), "I ");
}

static void write_test_wav(const std::string &path, int rate, int frames) {
    std::ofstream f(path, std::ios::binary);
    auto w32 = [&](uint32_t v) { f.write(reinterpret_cast<const char *>(&v), 4); };
    auto w16 = [&](uint16_t v) { f.write(reinterpret_cast<const char *>(&v), 2); };
    f.write("RIFF", 4); w32(36 + frames * 2); f.write("WAVE", 4);
    f.write("fmt ", 4); w32(16); w16(1); w16(1); w32(rate); w32(rate * 2); w16(2); w16(16);
    f.write("data", 4); w32(frames * 2);
    for (int i = 0; i < frames; ++i) w16(static_cast<uint16_t>(i % 2 ? 1000 : -1000));
}

static void test_clips() {
    CHECK_EQ_STR(clip_id("K"), "K");
    CHECK_EQ_STR(clip_id("k"), "K");
    CHECK_EQ_STR(clip_id("/"), "u2f");
    CHECK_EQ_STR(clip_id("<AR>"), "pro_AR");
    const std::string path = "/tmp/cm_test_clip.wav";
    write_test_wav(path, 24000, 2400);  // 100 ms
    auto pcm = load_wav(path, 48000);
    CHECK(pcm != nullptr);
    CHECK(pcm && pcm->size() >= 4790 && pcm->size() <= 4800);
    CHECK(load_wav("/nonexistent.wav", 48000) == nullptr);

    // Engine plays Morse then the clip, then stops.
    AudioEngine e(48000);
    Settings s;
    e.apply(s);
    e.play_text("E");
    e.play_silence(100);
    e.play_clip(pcm);
    std::vector<int16_t> buf(480);
    int ms = 0;
    while (e.playing() && ms < 2000) {
        e.render(buf.data(), buf.size());
        ms += 10;
    }
    CHECK(ms >= 250 && ms <= 300);  // 60 + 100 + 100 ms

    auto words = load_word_list("data/words/ham.txt");
    CHECK(!words.empty());
    CHECK(std::find(words.begin(), words.end(), "QTH") != words.end());
}

static void test_trainer() {
    Progress p;
    for (int i = 0; i < 10; ++i) p.record("K", true, 500);
    for (int i = 0; i < 10; ++i) p.record("M", i < 3, 1500);
    CHECK(p.get("K")->accuracy() == 1.0);
    CHECK_NEAR(p.get("K")->avg_ms, 500, 1);
    CHECK(pick_weight(p.get("M")) > pick_weight(p.get("K")));
    CHECK(pick_weight(nullptr) > pick_weight(p.get("K")));

    // Adaptive picking favours the weak character.
    Picker pk(42);
    std::map<std::string, int> counts;
    for (int i = 0; i < 2000; ++i) counts[pk.pick({"K", "M"}, &p)]++;
    CHECK(counts["M"] > counts["K"] * 2);
    // Uniform: even counts, random order (not alternating), runs of at most 3.
    {
        Picker u(7);
        std::map<std::string, int> c2;
        std::string prev;
        int run = 0, max_run = 0, switches = 0;
        for (int i = 0; i < 1000; ++i) {
            std::string c = u.pick({"K", "M"}, nullptr);
            c2[c]++;
            if (c == prev) {
                ++run;
            } else {
                run = 1;
                if (!prev.empty()) ++switches;
            }
            max_run = std::max(max_run, run);
            prev = c;
        }
        CHECK(std::abs(c2["K"] - c2["M"]) <= 4);
        CHECK(max_run <= 3);
        CHECK(max_run >= 2);
        CHECK(switches < 900);  // strict alternation would be 999
    }
    CHECK(pk.group({"K", "M"}, 5, nullptr).size() == 5);

    // Focus review: who is struggling this session, and long term.
    {
        SessionTracker t;
        for (int i = 0; i < 5; ++i) t.record("K", true);
        t.record("M", false);
        t.record("M", true);
        CHECK(t.struggling().empty());
        t.record("M", false);
        t.record("U", false);
        auto s = t.struggling();
        CHECK(s.size() == 1 && s[0] == "M");
        auto w = weak_symbols(p, {"K", "M", "U"});
        CHECK(w.size() == 1 && w[0] == "M");
        auto f = focus_pool(w, {"K", "M", "U"}, p);
        CHECK(f.size() == 2 && f[0] == "M" && f[1] == "U");  // U is new, so weaker than K
    }

    // Save and load.
    const std::string path = "/tmp/cm_test_progress.txt";
    CHECK(p.save(path));
    Progress q;
    CHECK(q.load(path));
    CHECK(q.get("M")->attempts == 10);
    CHECK(q.get("M")->correct == 3);

    SessionScore sc;
    for (int i = 0; i < 24; ++i) sc.add(true, 400);
    CHECK(!koch_lesson_passed(sc, 90));
    sc.add(true, 400);
    CHECK(koch_lesson_passed(sc, 90));
    for (int i = 0; i < 5; ++i) sc.add(false, 0);
    CHECK(sc.percent() == 83);
    CHECK(!koch_lesson_passed(sc, 90));

    auto ok = compare_copy({"K", "M", "R"}, "kxr");
    CHECK(ok.size() == 3 && ok[0] && !ok[1] && ok[2]);
    auto shortc = compare_copy({"K", "M"}, "K");
    CHECK(shortc[0] && !shortc[1]);
}

static void test_text_sources() {
    using namespace morse;
    // Morse text: curly quotes, dashes, accents, unsendable symbols.
    CHECK(to_morse_text("Caf\xc3\xa9 \xe2\x80\x9cyes\xe2\x80\x9d \xe2\x80\x94 it\xe2\x80\x99s 50% *ok*\n\tnow") ==
          "CAFE \"YES\" - IT'S 50 OK NOW");
    CHECK(strip_html("&lt;p&gt;Solar flux &amp;amp; K index&lt;/p&gt;&lt;br /&gt;Next") .find("Solar flux & K index") !=
          std::string::npos);
    CHECK(strip_html("a<script>var x=1;</script>b") == "a b");

    const std::string rss = R"(<?xml version="1.0"?><rss version="2.0"><channel><title>Ch</title>
<item><title>The ARRL Solar Update</title><link>https://example.org/a</link>
<description>&lt;p&gt;Sunspot numbers &lt;em&gt;rose&lt;/em&gt;.&lt;/p&gt;</description></item>
<item><title><![CDATA[Second & last]]></title><description><![CDATA[<b>Bold</b> text]]></description></item>
</channel></rss>)";
    auto items = parse_feed(rss);
    CHECK(items.size() == 2);
    if (items.size() == 2) {
        CHECK(items[0].title == "The ARRL Solar Update");
        CHECK(items[0].link == "https://example.org/a");
        CHECK(to_morse_text(items[0].text) == "SUNSPOT NUMBERS ROSE.");
        CHECK(items[1].title == "Second & last");
        CHECK(to_morse_text(items[1].text) == "BOLD TEXT");
    }
    const std::string atom = R"(<feed><entry><title>Atom one</title><link href="https://x.org/1"/><summary>Hi there</summary></entry></feed>)";
    auto a = parse_feed(atom);
    CHECK(a.size() == 1 && a[0].link == "https://x.org/1" && a[0].text == "Hi there");

    const std::string arch = R"(<a href="/w1awbulletinsissue?issue=2026-12-09&amp;code=ARLX008">x</a>
<a href="https://www.arrl.org/w1awbulletinsissue?issue=2026-12-04&code=ARLB041">y</a>
<a href="/w1awbulletinsissue?issue=2026-12-09&amp;code=ARLX008">dup</a>
<a href="https://www.arrl.org/w1awbulletinspropagationissue?issue=2026-12-11&code=ARLP051">p</a>)";
    auto links = w1aw_links(arch);
    CHECK(links.size() == 3);
    if (links.size() == 3) {
        CHECK(links[2].second == "https://www.arrl.org/w1awbulletinspropagationissue?issue=2026-12-11&code=ARLP051");
        CHECK(links[0].first == "ARLX008 2026-12-09");
        CHECK(links[1].second == "https://www.arrl.org/w1awbulletinsissue?issue=2026-12-04&code=ARLB041");
    }
    const std::string page = "<html><td>SB SPCL @ ARL $ARLX008<br>ZCZC AX08<br>QST de W1AW<br>Special Bulletin 8 "
                             "ARLX008<br>W1AW closes early.<br>NNNN<br>/EX</td></html>";
    const std::string b = w1aw_text(page);
    CHECK(b.rfind("QST de W1AW", 0) == 0);
    CHECK(b.find("closes early") != std::string::npos && b.find("NNNN") == std::string::npos);

    const std::string gj = R"({"count":2,"next":null,"results":[
 {"id":1661,"title":"The Adventures of Sherlock Holmes","authors":[{"name":"Doyle, Arthur Conan","birth_year":1859}],
  "copyright":false,"formats":{"text/plain; charset=us-ascii":"https://www.gutenberg.org/ebooks/1661.txt.utf-8"}},
 {"id":99999,"title":"Still \"in\" copyright é","authors":[],"copyright":true}]})";
    auto books = parse_gutendex(gj);
    CHECK(books.size() == 1);
    if (!books.empty()) {
        CHECK(books[0].id == 1661);
        CHECK(books[0].author == "Arthur Conan Doyle");
    }
    CHECK(gutendex_search_url("call of the wild!") == "https://gutendex.com/books/?languages=en&search=call%20of%20the%20wild");
    CHECK(gutenberg_text_url(11) == "https://www.gutenberg.org/cache/epub/11/pg11.txt");
    CHECK(gutenberg_body("Header\n*** START OF THE PROJECT GUTENBERG EBOOK X ***\nChapter 1\nText.\n*** END OF THE "
                         "PROJECT\nLicence") == "Chapter 1\nText.");

    {
        std::string filler(2000, 'x');
        for (size_t i = 100; i < filler.size(); i += 100) filler[i] = ' ';
        const std::string book = "Contents\nCHAPTER I. Down the Rabbit-Hole\nCHAPTER II. The Pool of Tears\n"
                                 "Preface\nSome preface.\n\nCHAPTER I.\nDown the Rabbit-Hole\nAlice was " +
                                 filler + "\nCHAPTER II.\nMore " + filler;
        const size_t st = story_start(book);
        CHECK(book.compare(st, 31, "CHAPTER I.\nDown the Rabbit-Hole") == 0);
        CHECK(story_start("No chapters here at all.") == 0);
    }
    if (std::system("rm -rf /tmp/cm_test_books") != 0) std::printf("could not clear test books\n");
    Bookshelf shelf("/tmp/cm_test_books");
    CHECK(shelf.store(11, "*** START OF X ***\nAlice was beginning\n*** END OF X", {11, "Alice | Wonderland", "Lewis Carroll"}));
    CHECK(shelf.has(11));
    CHECK(shelf.load(11) == "ALICE WONDERLAND. BY LEWIS CARROLL. ALICE WAS BEGINNING");
    shelf.set_position(11, 7);
    Bookshelf again("/tmp/cm_test_books");
    CHECK(again.position(11) == 7);
    CHECK(!again.books().empty() && again.books()[0].title == "Alice / Wonderland");

    {
        WebCache cache("/tmp/cm_test_cache/a/b");
        cache.put("https://example.org/feed", "<rss>hi</rss>");
        std::string got;
        long when = 0;
        CHECK(cache.get("https://example.org/feed", got, &when) && got == "<rss>hi</rss>" && when > 0);
        CHECK(!cache.get("https://example.org/other", got));
    }
    std::string body, err;
    CHECK(!fetch_url("file:///etc/passwd", body, err));
    CHECK(!fetch_url("https://x.org/'; rm -rf /", body, err));
}

static void test_exchanges() {
    using namespace morse;
    std::mt19937 rng(5);
    MyStation me;
    me.call = "K9MKE";
    me.name = "ANDY";
    me.state = "IL";
    for (const auto &t : exchange_types()) {
        for (int i = 0; i < 20; ++i) {
            Station st = make_station(t, rng);
            const std::string cq = fill(t.cq, st, me), reply = fill(t.reply, st, me);
            CHECK(cq.find('{') == std::string::npos && reply.find('{') == std::string::npos);
            CHECK(reply.find("K9MKE") != std::string::npos);
            // Every character can be sent.
            for (const auto &tok : tokenize(cq + " " + reply)) CHECK(tok == " " || pattern_for(tok) != nullptr);
            // A perfect copy scores every field.
            std::string copy;
            std::stringstream fs(t.fields);
            std::string f;
            while (fs >> f) copy += st.get(f) + " ";
            auto ok = check_copy(t, st, copy);
            CHECK(std::all_of(ok.begin(), ok.end(), [](bool b) { return b; }));
        }
    }
    const auto &pota = exchange_types()[0];
    Station st;
    st.call = "W1AW";
    st.fields = {{"RST", "5NN"}, {"ST", "CT"}};
    auto ok = check_copy(pota, st, "w1aw 599 ma");
    CHECK(ok.size() == 3 && ok[0] && ok[1] && !ok[2]);
    int total = 0;
    CHECK(count_matching_words("TU UR 5NN IL IL 73", "TU 599 IL IL 73", &total) == 5 && total == 6);
}

static void test_bluetooth() {
    using namespace morse;
    const std::string out =
        "== 11:22:33:44:55:66\n\tName: Phone\n\tIcon: phone\n\tPaired: yes\n\tConnected: no\n"
        "== AA:BB:CC:DD:EE:FF\n\x1b[0;94m\tName: WH-1000XM4\x1b[0m\n\tAlias: Sony\n\tIcon: audio-headset\n"
        "\tPaired: yes\n\tConnected: yes\n"
        "== bogus\n\tName: x\n"
        "== 01:02:03:04:05:06\n\tIcon: audio-headphones\n";
    bool missing = true;
    auto d = parse_bt_status(out, &missing);
    CHECK(!missing);
    CHECK(d.size() == 3);
    CHECK(d[0].addr == "AA:BB:CC:DD:EE:FF" && d[0].name == "WH-1000XM4" && d[0].connected && d[0].audio());
    CHECK(d[1].name == "01:02:03:04:05:06" && d[1].audio());
    CHECK(d[2].name == "Phone" && d[2].paired && !d[2].audio());
    parse_bt_status("BT_MISSING\n", &missing);
    CHECK(missing);
    CHECK(valid_bt_addr("AA:bb:01:02:03:04") && !valid_bt_addr("AA:BB:01:02:03") && !valid_bt_addr("AA;BB:01:02:03:04"));
    CHECK(bt_connect_script("$(rm -rf /)") == "echo RESULT FAIL");
    auto r = parse_bt_connect("LOG Attempting to connect\nLOG Failed to connect: org.bluez.Error.Failed br-connection-profile-unavailable\nRESULT\n");
    CHECK(!r.connected && r.route.empty() && r.detail.find("profile-unavailable") != std::string::npos);
    r = parse_bt_connect("CONNECTED\nROUTE bluealsa\nRESULT\n");
    CHECK(r.connected && r.route == "bluealsa");
    r = parse_bt_connect("CONNECTED\nROUTE pulse bluez_output.AA_BB_CC_DD_EE_FF.1\nRESULT\n");
    CHECK(r.route == "pulse" && r.sink == "bluez_output.AA_BB_CC_DD_EE_FF.1");
    r = parse_bt_connect("CONNECTED\nROUTE pulse bad';rm\nRESULT\n");
    CHECK(r.connected && r.route.empty());
    r = parse_bt_connect("ROUTE bluealsa\nRESULT\n");
    CHECK(r.route.empty());
    auto sup = parse_bt_support("HAVE bluez\nHAVE bluealsa-installed\n");
    CHECK(sup.bluez && sup.installed_bluealsa && !sup.bluealsa && !sup.ready());
    CHECK(parse_bt_support("HAVE bluez\nHAVE pulse\n").ready());
    AsyncCommand c;
    c.start("echo hello");
    for (int i = 0; i < 200 && !c.finished(); ++i) usleep(10000);
    CHECK(c.output() == "hello\n");
}

static void test_pota() {
    using namespace morse;
    const std::string json =
        "[{\"spotId\":1,\"activator\":\"w1aw\",\"frequency\":\"14062\",\"mode\":\"CW\",\"reference\":\"US-1234\","
        "\"name\":\"Example State Park\",\"locationDesc\":\"US-CT\"},"
        "{\"activator\":\"VE3XYZ\",\"mode\":\"SSB\",\"reference\":\"CA-0001\",\"parkName\":\"Some | Park\","
        "\"locationDesc\":\"CA-ON\"},"
        "{\"activator\":\"DL1ABC\",\"mode\":\"CW\",\"reference\":\"DE-0005\",\"name\":\"Wald\",\"locationDesc\":\"DE-BY\"},"
        "{\"activator\":\"\",\"reference\":\"US-1\"}]";
    auto spots = parse_pota_spots(json);
    CHECK(spots.size() == 3);
    CHECK(spots[0].call == "W1AW" && spots[0].ref == "US-1234" && spots[0].state == "CT" && spots[0].park == "Example State Park");
    CHECK(spots[1].call == "DL1ABC" && spots[1].state.empty());
    CHECK(spots[2].state == "ON" && spots[2].park.find('|') == std::string::npos);
    CHECK(parse_pota_spots("not json").empty());

    ActivatorStore st("/tmp/cm_test_pota/acts.txt");
    if (std::system("rm -rf /tmp/cm_test_pota") != 0) printf("rm failed\n");
    st.merge(spots);
    st.merge({spots[2]});
    CHECK(st.save());
    ActivatorStore st2("/tmp/cm_test_pota/acts.txt");
    st2.load();
    CHECK(st2.all().size() == 3 && st2.all()[0].call == "VE3XYZ" && st2.all()[0].seen == 2);

    std::mt19937 rng(3);
    for (int r = 0; r < 50; ++r) {
        Activator a = r % 2 ? random_activator(rng) : spots[r % 3];
        auto run = make_pota_run(a, rng);
        CHECK(run.size() >= 10);
        CHECK(run.front().text.find(a.call) != std::string::npos && run.front().who == 0);
        CHECK(run.back().text.find("QRT") != std::string::npos);
        for (const auto &l : run) {
            for (const auto &tok : tokenize(l.text)) CHECK(tok == " " || pattern_for(tok) != nullptr);
        }
    }
}

// Key `text` with dit `dit` ms, dah ratio `ratio`, letter gap `lg` dits.
static std::vector<morse::Edge> key_text(const std::string &text, double dit, double ratio, double lg, double jitter,
                                         unsigned seed) {
    std::mt19937 rng(seed);
    std::uniform_real_distribution<double> j(1 - jitter, 1 + jitter);
    std::vector<morse::Edge> e;
    double t = 1000;
    for (const auto &tok : morse::tokenize(text)) {
        if (tok == " ") {
            t += dit * 4 * j(rng);  // 3 already added after the letter, total 7
            continue;
        }
        const char *p = morse::pattern_for(tok);
        for (const char *c = p; *c; ++c) {
            e.push_back({true, t});
            t += (*c == '.' ? dit : dit * ratio) * j(rng);
            e.push_back({false, t});
            t += dit * (c[1] ? 1 : lg) * j(rng);
        }
    }
    return e;
}

static void test_fist() {
    using namespace morse;
    auto good = analyse_fist(key_text("PARIS PARIS PARIS CQ DE K9MKE", 60, 3.0, 3.0, 0.05, 1));
    CHECK(good.enough());
    CHECK(std::fabs(good.ratio - 3.0) < 0.2);
    CHECK(std::fabs(good.wpm - 20) < 1.5);
    CHECK(std::fabs(good.letter_gap - 3.0) < 0.4);
    CHECK(std::fabs(good.word_gap - 7.0) < 1.0);
    CHECK(good.tips.size() == 1 && good.tips[0].find("Nice") == 0);
    auto bad = analyse_fist(key_text("PARIS PARIS PARIS CQ DE K9MKE", 60, 2.2, 1.8, 0.05, 2));
    CHECK(bad.ratio < 2.5);
    CHECK(!bad.tips.empty() && bad.tips[0].find("Dahs are short") == 0);
    bool letters_tip = false;
    for (auto &t : bad.tips) letters_tip |= t.find("Letters run together") == 0;
    CHECK(letters_tip);
    CHECK(!analyse_fist({}).enough());
}

static void test_own_books() {
    using namespace morse;
    if (std::system("rm -rf /tmp/cm_own_books && mkdir -p /tmp/cm_own_books") != 0) return;
    {
        std::ofstream f("/tmp/cm_own_books/my_field_day_story.txt");
        f << "It was a dark and stormy contest.\n";
    }
    Bookshelf shelf("/tmp/cm_own_books");
    auto b = shelf.books();
    CHECK(b.size() == 1 && b[0].title == "my field day story" && b[0].id >= 900000000);
    CHECK(shelf.load(b[0].id).find("DARK AND STORMY") != std::string::npos);
    Bookshelf again("/tmp/cm_own_books");
    CHECK(again.books().size() == 1);
}

static void test_custom_lists() {
    using namespace morse;
    if (std::system("rm -rf /tmp/cm_lists") != 0) return;
    auto lists = load_custom_lists("/tmp/cm_lists");
    CHECK(lists.size() == 1 && lists[0].name == "example" && lists[0].items.size() == 6);
    CustomList l;
    l.path = "/tmp/cm_lists/" + new_list_name("/tmp/cm_lists") + ".txt";
    l.items = {"cq de k9mke", "  qrl?  ", "caf\xc3\xa9"};
    CHECK(save_custom_list(l));
    auto back = load_custom_list(l.path);
    CHECK(back.name == "list 1");
    CHECK(back.items.size() == 3 && back.items[0] == "CQ DE K9MKE" && back.items[1] == "QRL?");
    CHECK(new_list_name("/tmp/cm_lists") == "list 2");
}

static void test_qso_sim() {
    using namespace morse;
    CHECK(looks_like_call("W1AW") && looks_like_call("K9MKE") && looks_like_call("VE3ABC") && looks_like_call("2E0XYZ"));
    CHECK(looks_like_call("W5ABC/P") && looks_like_call("DL/K9MKE"));
    CHECK(!looks_like_call("5NN") && !looks_like_call("599") && !looks_like_call("IC7300") && !looks_like_call("FT991A"));
    CHECK(!looks_like_call("73") && !looks_like_call("CQ") && !looks_like_call("K3") && !looks_like_call("100W"));

    auto h = parse_over("w5abc de k9mke ga bob tnx fer call <BT> ur rst 5nn 5nn <BT> name hr is andy andy "
                        "<BT> qth chicago il chicago il <BT> hw? w5abc de k9mke kn");
    CHECK(h.name == "ANDY" && h.qth == "CHICAGO IL" && h.rst == "599");
    CHECK(h.calls.size() == 2 && h.calls[0] == "W5ABC" && h.calls[1] == "K9MKE");
    CHECK(!h.cq && !h.again && !h.closing);
    h = parse_over("CQ CQ DE K9MKE K9MKE K");
    CHECK(h.cq && h.calls.size() == 1 && h.calls[0] == "K9MKE");
    CHECK(parse_over("AGN?").again && parse_over("TNX FER QSO 73 <SK>").closing);
    h = parse_over("R TNX RIG HR IC7300 100W ANT DIPOLE HW?");
    CHECK(h.rig == "IC7300" && h.calls.empty());

    MyStation me;
    me.call = "K9MKE";
    for (unsigned seed = 1; seed < 40; ++seed) {
        QsoSim sim(me, seed, 9);
        // No CQ, or no call: nobody answers.
        CHECK(sim.on_over("TEST").text.empty() && sim.on_over("CQ CQ K").text.empty());
        auto r = sim.on_over("CQ CQ DE K9MKE K9MKE K");
        const std::string call = sim.partner().call;
        CHECK(sim.stage() == QsoSim::Stage::Answer && r.text.find("K9MKE DE " + call) == 0);
        CHECK(sim.on_over("AGN?").text == r.text);
        r = sim.on_over(call + " DE K9MKE GM UR 579 579 NAME ANDY ANDY QTH CHICAGO IL HW? " + call + " DE K9MKE KN");
        CHECK(sim.heard_call_right() && sim.heard_name() == "ANDY" && sim.heard_qth() == "CHICAGO IL");
        CHECK(sim.heard_rst() == "579");
        CHECK(r.text.find("GM ANDY") != std::string::npos && r.text.find("MY CALL") == std::string::npos);
        r = sim.on_over("R TNX RIG HR KX2 5W ANT EFHW HW? KN");
        CHECK(r.text.find("FB ON UR KX2") != std::string::npos && sim.stage() == QsoSim::Stage::Close);
        r = sim.on_over("TNX FER QSO 73 <SK>");
        CHECK(sim.stage() == QsoSim::Stage::Done && r.text.find("<SK>") != std::string::npos);
        // Every reply can be sent.
        for (const auto &tok : tokenize(r.text)) CHECK(tok == " " || pattern_for(tok) != nullptr);
    }
    // A wrong call and no name: they correct the call and ask for the name.
    QsoSim sim(me, 7, 20);
    sim.on_over("CQ DE K9MKE K");
    auto r = sim.on_over("W0XYZ DE K9MKE UR 599 QTH CHICAGO KN");
    CHECK(!sim.heard_call_right() && r.text.find("MY CALL " + sim.partner().call) != std::string::npos);
    CHECK(r.text.find("UR NAME?") != std::string::npos && r.text.find("GE OM") != std::string::npos);
    for (const auto &tok : tokenize(r.text)) CHECK(tok == " " || pattern_for(tok) != nullptr);
    r = sim.on_over("NAME ANDY ANDY HW?");
    CHECK(r.text.find("FB ANDY") != std::string::npos);
    for (const auto &tok : tokenize(r.text)) CHECK(tok == " " || pattern_for(tok) != nullptr);
    // Chatting on instead of closing: they wrap up.
    r = sim.on_over("FB WX HR SUNNY");
    CHECK(sim.stage() == QsoSim::Stage::Done && r.text.find("QRT") != std::string::npos);
    CHECK(sim.on_over("73").text.empty());

    // Parsing the new pieces.
    h = parse_over("W5ABC DE K9MKE NAME? QTH ? QRS");
    CHECK(h.to_call == "W5ABC" && h.de_call == "K9MKE" && h.qrs && !h.again);
    CHECK(h.asks.size() == 2 && h.asks[0] == "NAME" && h.asks[1] == "QTH" && h.name.empty() && !h.has_content());
    CHECK(parse_over("QRL?").qrl && parse_over("PSE QRQ").qrq);

    // Your call copied wrong: send it again until they get it.
    {
        QsoSim s2(me, 11, 9);
        auto r2 = s2.on_over("CQ CQ DE K9MKF K");
        CHECK(s2.their_copy_of_my_call() == "K9MKF" && r2.hint.find("have you as K9MKF") != std::string::npos);
        r2 = s2.on_over("DE K9MKD K9MKD K");  // still wrong
        CHECK(s2.stage() == QsoSim::Stage::Answer && r2.text.find("K9MKD DE ") == 4);
        r2 = s2.on_over("K9MKE K9MKE K");  // right, no DE
        CHECK(s2.their_copy_of_my_call() == "K9MKE" && r2.hint.find("have you as") == std::string::npos);
        CHECK(r2.text.find("K9MKE DE " + s2.partner().call) != std::string::npos);
        // Now the real answer, without RST: they ask for it.
        const std::string c = s2.partner().call;
        r2 = s2.on_over(c + " DE K9MKE NAME ANDY KN");
        CHECK(s2.stage() == QsoSim::Stage::Ragchew && r2.text.find("MY RST?") != std::string::npos);
        // Ask for their name and QTH again: they resend, stage stays.
        r2 = s2.on_over("NAME? QTH? KN");
        CHECK(s2.stage() == QsoSim::Stage::Ragchew && r2.text.find("NAME " + s2.partner().name) != std::string::npos);
        CHECK(r2.text.find("QTH " + s2.partner().city) != std::string::npos);
        for (const auto &tok : tokenize(r2.text)) CHECK(tok == " " || pattern_for(tok) != nullptr);
        // QRS: they slow down and repeat.
        const std::string before = r2.text;
        r2 = s2.on_over("QRS");
        CHECK(s2.speed_change() == -4 && r2.text == "QRS " + before);
        // A correction mid-QSO, plus the report they asked for.
        r2 = s2.on_over(c + " DE K9MKE R UR 579 RIG HR KX2 KN");
        CHECK(r2.text.find("R RST 579") != std::string::npos && s2.heard_rst() == "579");
        for (const auto &tok : tokenize(r2.text)) CHECK(tok == " " || pattern_for(tok) != nullptr);
    }
}

static void test_audio_problem() {
    // A busy card: only point at pipewire-alsa where PipeWire is running.
    std::string t = audio_problem_text(-EBUSY, "Device or resource busy", true);
    CHECK(t.find("Another program") == 0 && t.find("pipewire-alsa") != std::string::npos);
    t = audio_problem_text(-EBUSY, "Device or resource busy", false);
    CHECK(t.find("Another program") == 0 && t.find("pipewire") == std::string::npos);
    // Anything else gives ALSA's own reason.
    CHECK_EQ_STR(audio_problem_text(-ENOENT, "No such file or directory", true),
                 "The speaker would not open: No such file or directory.");
}

int main() {
    test_table();
    test_timing();
    test_decoder();
    test_keyer();
    test_settings();
    test_koch();
    test_tone();
    test_engine();
    test_audio_problem();
    test_clips();
    test_trainer();
    test_text_sources();
    test_exchanges();
    test_bluetooth();
    test_pota();
    test_fist();
    test_own_books();
    test_custom_lists();
    test_qso_sim();
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
