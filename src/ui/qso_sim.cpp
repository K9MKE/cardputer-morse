// SPDX-License-Identifier: GPL-3.0-or-later
// QSO simulator: call CQ with your key, a station answers, and you have a
// short contact: calls and reports, then rig and weather, then 73.
//
// Your over ends when you finish with K, KN, BK, AR or SK and rest the key,
// after a longer rest, or when you press Enter. Their reply plays in their
// own tone, at your speed (QRS and QRQ change it); its text appears word
// by word as it is sent. Tab hides it for head copy.
#include <algorithm>
#include <cmath>
#include <ctime>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "core/log.h"
#include "core/qso_sim.h"
#include "ui/app.h"
#include "ui/theme.h"

namespace ui {

using platform::KeyEvent;

namespace {

int local_hour() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    return tm.tm_hour;
}

morse::MyStation station_from(const morse::Settings &s) {
    morse::MyStation me;
    if (!s.my_call.empty()) me.call = s.my_call;
    if (!s.my_name.empty()) me.name = s.my_name;
    if (!s.my_state.empty()) me.state = s.my_state;
    return me;
}

// The end of `text` that fits in `w` x `h`: whole lines dropped from the
// front first, then words.
std::string fit_tail(const std::string &text, const lv_font_t *f, int32_t w, int32_t h) {
    auto fits = [&](const std::string &s) {
        lv_point_t size;
        lv_text_get_size(&size, s.c_str(), f, 0, 0, w, LV_TEXT_FLAG_NONE);
        return size.y <= h;
    };
    std::string s = text;
    while (!s.empty() && !fits(s)) {
        size_t cut = s.find('\n');
        if (cut == std::string::npos) cut = s.find(' ');
        if (cut == std::string::npos) break;
        s.erase(0, cut + 1);
    }
    return s;
}

bool ends_over(const std::string &over) {
    std::stringstream ss(over);
    std::string w, last;
    while (ss >> w) last = w;
    return last == "K" || last == "KN" || last == "<KN>" || last == "BK" || last == "<AR>" || last == "AR" ||
           last == "<SK>" || last == "SK" || last == "EE";
}

// Hide their text (head copy). Kept while the app runs.
bool g_hide_them = false;

class QsoSimScreen : public Screen {
public:
    QsoSimScreen() : sim_(morse::MyStation{}, std::random_device{}(), local_hour()) {}

    std::string title() const override { return "QSO simulator"; }
    bool wants_text() const override { return true; }
    bool keyboard_keying() const override { return true; }
    std::string hints() const override {
        return g_hide_them ? "Key  Enter end over  Tab show text  Bksp clear  Esc"
                           : "Key  Enter end over  Tab hide text  Bksp clear  Esc";
    }

    void build(lv_obj_t *c) override {
        log_ = label(c, "", font::small(), color::text());
        lv_label_set_long_mode(log_, LV_LABEL_LONG_WRAP);
        lv_obj_set_size(log_, kScreenW - 16, kLogH);
        lv_obj_align(log_, LV_ALIGN_TOP_LEFT, 8, 2);
        over_lbl_ = label(c, "", font::body(), color::accent());
        lv_label_set_long_mode(over_lbl_, LV_LABEL_LONG_CLIP);
        lv_obj_set_size(over_lbl_, kScreenW - 16, 18);
        lv_obj_align(over_lbl_, LV_ALIGN_TOP_LEFT, 8, kLogH + 4);
        status_ = label(c, "", font::small(), color::muted());
        lv_label_set_long_mode(status_, LV_LABEL_LONG_WRAP);
        lv_obj_set_size(status_, kScreenW - 16, kContentH - kLogH - 26);
        lv_obj_align(status_, LV_ALIGN_TOP_LEFT, 8, kLogH + 24);
        if (!started_) {
            started_ = true;
            sim_ = morse::QsoSim(station_from(app->settings()), std::random_device{}(), local_hour());
            hint_ = sim_.start_hint();
            if (app->settings().my_call.empty()) hint_ += "  (set your call in Settings > My station)";
            if (demo_) run_demo();
        }
        app->engine().reset_decoder();
        show();
    }

    bool on_key(const KeyEvent &ev) override {
        auto &eng = app->engine();
        if (ev.key == platform::K_TAB) {
            g_hide_them = !g_hide_them;
            app->refresh_hints();
            show();
            return true;
        }
        if (ev.key == platform::K_ENTER) {
            if (sim_.stage() == morse::QsoSim::Stage::Done && over_.empty()) {
                restart();
            } else if (!over_.empty()) {
                submit();
            }
            return true;
        }
        if (ev.key == platform::K_BACKSPACE) {
            over_.clear();
            eng.reset_decoder();
            show();
            return true;
        }
        return ev.key < 0x100;  // letters key the keyer (keyboard keying)
    }

    void tick() override {
        auto &eng = app->engine();
        if (eng.playing()) {
            eng.take_decoded();  // ignore keying over the other station
            was_playing_ = true;
            const int m = eng.last_marker();
            if (m != shown_marker_) {
                shown_marker_ = m;
                show();
            }
            return;
        }
        if (was_playing_) {
            was_playing_ = false;
            shown_marker_ = kAllWords;
            eng.reset_decoder();
            last_key_ms_ = App::millis();
            if (sim_.stage() == morse::QsoSim::Stage::Done) finish();
            show();
        }
        const std::string d = eng.take_decoded();
        const std::string pattern = eng.current_pattern();
        if (!d.empty()) {
            for (char ch : d) {
                if (ch == ' ') {
                    if (!over_.empty() && over_.back() != ' ') over_ += ' ';
                } else {
                    over_ += ch;
                }
            }
            last_key_ms_ = App::millis();
            show();
        } else if (!pattern.empty()) {
            last_key_ms_ = App::millis();
        }
        if (!pattern.empty() || pattern != shown_pattern_) {
            shown_pattern_ = pattern;
            show_over();
        }
        // The over ends after K, KN, AR or SK and a rest, or a long rest.
        if (!over_.empty() && pattern.empty()) {
            const uint32_t idle = App::millis() - last_key_ms_;
            if ((ends_over(over_) && idle > 1200) || idle > 4000) submit();
        }
    }

    void set_demo() { demo_ = true; }

private:
    static constexpr int kLogH = 84;
    static constexpr int kAllWords = 1 << 30;

    struct Line {
        bool them;
        std::string text;
        int marker = 0;  // marker of the first word, for their lines
        int wpm = 0;
    };

    void submit() {
        std::string sent = over_;
        while (!sent.empty() && sent.back() == ' ') sent.pop_back();
        over_.clear();
        if (sent.empty()) return;
        // Your sending speed, for theirs: from at least a few characters.
        if (sent.size() >= 4) {
            const double w = app->engine().keyed_wpm();
            if (w >= 5 && w <= 60) your_wpm_ = your_wpm_ > 0 ? (your_wpm_ + w) / 2.0 : w;
        }
        lines_.push_back({false, sent});
        const auto r = sim_.on_over(sent);
        if (!r.hint.empty()) hint_ = r.hint;
        if (!r.text.empty()) play_reply(r.text);
        morse::log::info("qso: sent '%s' at %.0f WPM -> '%s'", sent.c_str(), your_wpm_, r.text.c_str());
        show();
    }

    // Their speed: yours (so they slow down for you), their own small
    // difference, and any QRS or QRQ. Never faster than your setting
    // unless you ask with QRQ.
    void their_speed(double *char_wpm, double *eff_wpm) const {
        const auto &st = app->settings();
        const auto &p = sim_.partner();
        double base = your_wpm_ > 0 ? std::min<double>(your_wpm_, st.char_wpm) : st.char_wpm;
        base = std::round(base) + std::clamp(p.wpm_offset, -1, 1) + sim_.speed_change();
        *char_wpm = std::clamp(base, 5.0, 50.0);
        *eff_wpm = std::min<double>(*char_wpm, st.effective_wpm);
        if (*char_wpm < st.char_wpm) *eff_wpm = std::min(*char_wpm, std::max<double>(*eff_wpm, *char_wpm * 0.75));
    }

    void play_reply(const std::string &text) {
        auto &eng = app->engine();
        double cw = 0, ew = 0;
        their_speed(&cw, &ew);
        next_marker_ += 1000;
        lines_.push_back({true, text, next_marker_, static_cast<int>(cw)});
        eng.stop_playback();
        eng.play_silence(600);
        eng.play_words_as(text, sim_.partner().hz_offset, cw, ew, next_marker_);
        shown_marker_ = -1;
        was_playing_ = true;
    }

    // A sample contact with no sound, for the user guide's screenshot.
    void run_demo() {
        auto st = station_from(app->settings());
        if (app->settings().my_call.empty()) st.call = "K9MKE";
        sim_ = morse::QsoSim(st, 3, 14);
        const std::string me = st.call;
        auto over = [&](const std::string &sent) {
            lines_.push_back({false, sent});
            const auto r = sim_.on_over(sent);
            hint_ = r.hint;
            if (!r.text.empty()) lines_.push_back({true, r.text, 0, 18});
        };
        over("CQ CQ DE K9MKF K");
        over("DE " + me + " " + me + " K");
        const std::string them = sim_.partner().call;
        over(them + " DE " + me + " GA UR 599 NAME ANDY QTH CHICAGO IL HW? " + them + " DE " + me + " KN");
        over_ = "R TNX " + sim_.partner().name + " RIG HR KX2";
        shown_marker_ = kAllWords;
    }

    void finish() {
        const auto &p = sim_.partner();
        auto or_dash = [](const std::string &s) { return s.empty() ? std::string("-") : s; };
        hint_ = "Logged " + p.call + " " + p.name + " " + p.city + " " + p.state + " " + p.rst + ". They copied: " +
                or_dash(sim_.their_copy_of_my_call()) + ", " + or_dash(sim_.heard_name()) + ", " +
                or_dash(sim_.heard_qth()) + ", " + or_dash(sim_.heard_rst()) + ". Enter: new QSO";
        morse::log::info("qso: logged %s %s %s %s, they copied call %s name '%s' qth '%s' rst '%s'", p.call.c_str(),
                         p.name.c_str(), p.city.c_str(), p.rst.c_str(), sim_.their_copy_of_my_call().c_str(),
                         sim_.heard_name().c_str(), sim_.heard_qth().c_str(), sim_.heard_rst().c_str());
    }

    void restart() {
        sim_.restart();
        lines_.clear();
        over_.clear();
        hint_ = sim_.start_hint();
        app->engine().stop_playback();
        app->engine().reset_decoder();
        show();
    }

    // Their words sent so far: all of them once they have finished.
    std::string visible(const Line &l) const {
        if (shown_marker_ >= kAllWords || &l != &lines_.back()) return l.text;
        const int n = shown_marker_ - l.marker + 1;
        if (n <= 0) return "";
        std::stringstream ss(l.text);
        std::string w, out;
        for (int i = 0; i < n && ss >> w; ++i) out += (out.empty() ? "" : " ") + w;
        return out;
    }

    void show() {
        if (!log_) return;
        std::string text;
        for (const auto &l : lines_) {
            std::string line;
            if (!l.them) {
                line = "You: " + l.text;
            } else {
                line = "Them";
                if (l.wpm > 0) line += " " + std::to_string(l.wpm) + "wpm";
                line += ": " + (g_hide_them ? std::string("(hidden, Tab shows)") : visible(l));
            }
            text += (text.empty() ? "" : "\n") + line;
        }
        lv_label_set_text(log_, fit_tail(text, font::small(), kScreenW - 16, kLogH).c_str());
        lv_label_set_text(status_, hint_.c_str());
        show_over();
    }

    void show_over() {
        if (!over_lbl_) return;
        std::string s = over_ + (shown_pattern_.empty() ? "_" : " " + shown_pattern_);
        // Keep the newest keying in view.
        const lv_font_t *f = font::body();
        size_t start = 0;
        while (start < s.size() && lv_text_get_width(s.c_str() + start, s.size() - start, f, 0) > kScreenW - 16) ++start;
        lv_label_set_text(over_lbl_, s.c_str() + start);
    }

    morse::QsoSim sim_;
    std::vector<Line> lines_;
    std::string over_, hint_, shown_pattern_;
    bool demo_ = false, started_ = false, was_playing_ = false;
    int shown_marker_ = kAllWords, next_marker_ = 0;
    double your_wpm_ = 0;
    uint32_t last_key_ms_ = 0;
    lv_obj_t *log_ = nullptr, *over_lbl_ = nullptr, *status_ = nullptr;
};

}  // namespace

std::unique_ptr<Screen> make_qso_sim_screen(bool demo) {
    auto s = std::make_unique<QsoSimScreen>();
    if (demo) s->set_demo();
    return s;
}

}  // namespace ui
