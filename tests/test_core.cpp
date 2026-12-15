// SPDX-License-Identifier: GPL-3.0-or-later
// Unit tests for the Morse engine. No framework needed: run the binary,
// it prints failures and exits non-zero if any check fails.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include "core/audio_engine.h"
#include "core/clips.h"
#include "core/trainer.h"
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
    CHECK_EQ_STR(decode_elements(render_text("HI OM", t), 20, (t.char_gap_ms + t.word_gap_ms) / 2), "HI OM");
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
    // A mono plug grounds the ring for good: after a short tone the stuck
    // contact is ignored and the tip still keys.
    Keyer km;
    km.set_params(kp);
    CHECK(km.update(0, false, true));
    CHECK(!km.update(Keyer::kStuckMs + 1, false, true));
    CHECK(km.update(Keyer::kStuckMs + 50, true, true));
    CHECK(!km.update(Keyer::kStuckMs + 100, false, true));
    // Once the ring opens it counts again.
    CHECK(!km.update(Keyer::kStuckMs + 150, false, false));
    CHECK(km.update(Keyer::kStuckMs + 200, false, true));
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
    a.speech = SpeechStyle::LetterName;
    Settings b;
    CHECK(b.from_json(a.to_json()));
    CHECK(b.char_wpm == 28);
    CHECK(b.effective_wpm == 15);
    CHECK(b.keyer == KeyerMode::Ultimatic);
    CHECK(b.spacing == SpacingStyle::Wordsworth);
    CHECK(b.swap_paddles);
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

int main() {
    test_table();
    test_timing();
    test_decoder();
    test_keyer();
    test_settings();
    test_koch();
    test_tone();
    test_engine();
    test_clips();
    test_trainer();
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
