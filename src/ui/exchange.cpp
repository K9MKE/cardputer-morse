// SPDX-License-Identifier: GPL-3.0-or-later
// On-air exchange practice: POTA, SOTA, Field Day and contests.
//
// Copy: a station calls CQ, you type its call; it then sends its exchange
// to you and you type that. Send: you hear the CQ, key your call, hear
// the reply, and key your exchange back.
#include <algorithm>
#include <cstdio>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "core/exchange.h"
#include "core/log.h"
#include "core/pota.h"
#include "core/text_source.h"
#include "ui/app.h"
#include "ui/theme.h"

namespace ui {

using platform::KeyEvent;

namespace {

morse::MyStation my_station(const morse::Settings &s) {
    morse::MyStation me;
    if (!s.my_call.empty()) me.call = s.my_call;
    if (!s.my_name.empty()) me.name = s.my_name;
    if (!s.my_state.empty()) me.state = s.my_state;
    return me;
}

std::vector<std::string> split_words(const std::string &s) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string w;
    while (ss >> w) out.push_back(w);
    return out;
}

int find_type(const std::string &id) {
    const auto &t = morse::exchange_types();
    for (size_t i = 0; i < t.size(); ++i) {
        if (id == t[i].id) return static_cast<int>(i);
    }
    return 0;
}

class ExchangeScreen : public Screen {
public:
    ExchangeScreen(bool send, std::string type) : send_(send), fixed_(std::move(type)), rng_(std::random_device{}()) {}

    std::string title() const override {
        const std::string what = fixed_ == "pota" ? "POTA" : "Contest";
        return what + (send_ ? " send" : " copy");
    }
    bool wants_text() const override { return true; }
    bool keyboard_keying() const override { return send_; }
    std::string hints() const override {
        return send_ ? "Key it  Enter done/next  Tab replay  Esc" : "Type it  Enter check/next  Tab replay  Esc";
    }

    void build(lv_obj_t *c) override {
        info_ = label(c, "", font::small(), color::muted());
        lv_obj_align(info_, LV_ALIGN_TOP_LEFT, 8, 3);
        score_ = label(c, "", font::small(), color::muted());
        lv_obj_align(score_, LV_ALIGN_TOP_RIGHT, -8, 3);
        heard_ = label(c, "", font::body(), color::muted());
        lv_label_set_long_mode(heard_, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(heard_, kScreenW - 16);
        lv_obj_align(heard_, LV_ALIGN_TOP_LEFT, 8, 20);
        typed_ = label(c, "", font::title(), color::text());
        lv_label_set_long_mode(typed_, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(typed_, kScreenW - 16);
        lv_obj_align(typed_, LV_ALIGN_TOP_LEFT, 8, 60);
        status_ = label(c, "", font::small(), color::muted());
        lv_label_set_long_mode(status_, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(status_, kScreenW - 16);
        lv_obj_align(status_, LV_ALIGN_BOTTOM_LEFT, 8, -3);
        if (!started_) {
            started_ = true;
            next();
        } else {
            show();
        }
    }

    bool on_key(const KeyEvent &ev) override {
        auto &eng = app->engine();
        if (ev.key == platform::K_TAB) {
            eng.stop_playback();
            eng.play_text(stage_ == Stage::Call ? cq_ : reply_);
            if (send_) eng.reset_decoder();
            return true;
        }
        if (ev.key == platform::K_ENTER) {
            if (stage_ == Stage::Done) {
                next();
            } else {
                submit();
            }
            return true;
        }
        if (send_ || stage_ == Stage::Done) return ev.key < 0x100;  // swallow letters (keyboard keying)
        if (ev.key == platform::K_BACKSPACE) {
            if (!typed_text_.empty()) typed_text_.pop_back();
        } else if (ev.key >= 32 && ev.key < 127 && typed_text_.size() < 40) {
            char ch = static_cast<char>(ev.key);
            if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 32);
            typed_text_ += ch;
        } else {
            return false;
        }
        show();
        return true;
    }

    void tick() override {
        if (!send_ || stage_ == Stage::Done) return;
        auto &eng = app->engine();
        if (eng.playing()) {
            eng.take_decoded();  // ignore anything keyed over the other station
            return;
        }
        std::string d = eng.take_decoded();
        const std::string pattern = eng.current_pattern();
        if (!d.empty()) {
            for (char ch : d) {
                if (ch == ' ') {
                    if (!typed_text_.empty() && typed_text_.back() != ' ') typed_text_ += ' ';
                } else {
                    typed_text_ += ch;
                }
            }
            last_key_ms_ = App::millis();
            show();
        } else if (!pattern.empty()) {
            last_key_ms_ = App::millis();
        }
        if (!pattern.empty()) {
            lv_label_set_text(typed_, (typed_text_ + " " + pattern).c_str());
        }
        // Done when every expected word is in and the key has rested for a
        // word gap or two.
        const auto want = split_words(expected_send()).size();
        const auto have = split_words(typed_text_).size();
        if (have >= want && pattern.empty() && App::millis() - last_key_ms_ > 1500) submit();
    }

private:
    enum class Stage { Call, Exchange, Done };

    std::string expected_send() const {
        const auto me = my_station(app->settings());
        return stage_ == Stage::Call ? me.call : morse::fill(type().mine, st_, me);
    }

    const morse::ExchangeType &type() const { return morse::exchange_types()[type_]; }

    void next() {
        const auto &s = app->settings();
        if (!fixed_.empty()) {
            type_ = find_type(fixed_);
        } else {
            std::vector<int> on;
            for (size_t i = 0; i < morse::exchange_types().size(); ++i) {
                if ((s.exchanges >> i) & 1) on.push_back(static_cast<int>(i));
            }
            if (on.empty()) on.push_back(0);
            type_ = on[std::uniform_int_distribution<size_t>(0, on.size() - 1)(rng_)];
        }
        const auto me = my_station(s);
        st_ = morse::make_station(type(), rng_);
        cq_ = morse::fill(type().cq, st_, me);
        reply_ = morse::fill(type().reply, st_, me);
        stage_ = Stage::Call;
        typed_text_.clear();
        lv_obj_set_style_text_color(typed_, color::text(), 0);
        call_ok_ = false;
        lv_label_set_text(info_, (std::string(type().name) + (s.my_call.empty() ? "  (no call set)" : "")).c_str());
        lv_obj_set_style_text_color(heard_, color::muted(), 0);
        lv_label_set_text(heard_, "Listening...");
        lv_label_set_text(status_, send_ ? "Answer the CQ: key your call" : "Copy the call, then Enter");
        play(cq_);
        show();
    }

    void play(const std::string &text) {
        auto &eng = app->engine();
        eng.stop_playback();
        eng.play_silence(400);
        eng.play_text(text);
        if (send_) eng.reset_decoder();
        last_key_ms_ = App::millis();
    }

    void show() {
        if (stage_ != Stage::Done) lv_label_set_text(typed_, (typed_text_ + "_").c_str());
        char buf[48];
        std::snprintf(buf, sizeof(buf), "%d QSOs  %d%%", qsos_, fields_ ? 100 * right_ / fields_ : 0);
        lv_label_set_text(score_, buf);
    }

    void submit() {
        const auto me = my_station(app->settings());
        if (stage_ == Stage::Call) {
            if (send_) {
                call_ok_ = split_words(typed_text_) == std::vector<std::string>{me.call};
                lv_label_set_text(heard_, ("Them: " + cq_).c_str());
                lv_label_set_text(status_, call_ok_ ? "They heard you. Copy their reply, then key your exchange"
                                                    : ("They got it as " + typed_text_ + ". Key your exchange").c_str());
            } else {
                const auto got = split_words(typed_text_);
                call_ok_ = !got.empty() && morse::check_copy(type(), st_, got[0])[0];
                lv_label_set_text(heard_, ("CQ: " + cq_).c_str());
                lv_label_set_text(status_, call_ok_ ? "Right. Now copy their exchange, then Enter"
                                                    : ("It was " + st_.call + ". Copy the exchange, then Enter").c_str());
            }
            lv_obj_set_style_text_color(heard_, call_ok_ ? color::good() : color::bad(), 0);
            ++fields_;
            if (call_ok_) ++right_;
            typed_text_.clear();
            stage_ = Stage::Exchange;
            play(reply_);
            show();
            return;
        }
        // Exchange.
        stage_ = Stage::Done;
        ++qsos_;
        std::string result;
        if (send_) {
            int total = 0;
            const std::string want = morse::fill(type().mine, st_, me);
            const int n = morse::count_matching_words(want, typed_text_, &total);
            fields_ += total;
            right_ += n;
            lv_label_set_text(heard_, ("Them: " + reply_).c_str());
            lv_obj_set_style_text_color(heard_, color::muted(), 0);
            result = "You: " + typed_text_ + "\nWant: " + want;
            lv_obj_set_style_text_color(typed_, n == total ? color::good() : color::bad(), 0);
            app->engine().stop_playback();
            app->engine().play_silence(300);
            app->engine().play_text(n == total ? "TU 73 EE" : "AGN?");
            lv_label_set_text(status_, n == total ? "Logged. Enter for the next one" : "Some words missed. Enter for the next");
        } else {
            // The call was copied already; score the rest.
            const auto names = split_words(type().fields);
            const auto ok = morse::check_copy(type(), st_, st_.call + " " + typed_text_);
            auto got = split_words(typed_text_);
            got.insert(got.begin(), st_.call);
            int n = 0;
            for (size_t i = 1; i < names.size(); ++i) {
                const std::string want = st_.get(names[i]);
                const std::string g = i < got.size() ? got[i] : "-";
                result += names[i] + " " + (ok[i] ? want : g + ">" + want) + "  ";
                n += ok[i];
            }
            fields_ += static_cast<int>(names.size()) - 1;
            right_ += n;
            lv_obj_set_style_text_color(heard_, color::muted(), 0);
            lv_label_set_text(heard_, ("Sent: " + reply_).c_str());
            lv_obj_set_style_text_color(typed_, n == static_cast<int>(names.size()) - 1 ? color::good() : color::bad(), 0);
            lv_label_set_text(status_, "Enter for the next station  Tab replay");
        }
        lv_label_set_text(typed_, result.c_str());
        show();
        morse::log::info("exchange %s %s: %s", type().id, send_ ? "send" : "copy", typed_text_.c_str());
    }

    bool send_;
    std::string fixed_;
    std::mt19937 rng_;
    int type_ = 0;
    morse::Station st_;
    std::string cq_, reply_, typed_text_;
    Stage stage_ = Stage::Call;
    bool started_ = false, call_ok_ = false;
    int qsos_ = 0, fields_ = 0, right_ = 0;
    uint32_t last_key_ms_ = 0;
    lv_obj_t *info_ = nullptr, *score_ = nullptr, *heard_ = nullptr, *typed_ = nullptr, *status_ = nullptr;
};

// ------------------------------------------------------------ exchange types
class ExchangeTypesScreen : public Screen {
public:
    std::string title() const override { return "Exchanges"; }
    std::string hints() const override { return "Up/Down pick  Enter/Left/Right on/off  Esc"; }

    void build(lv_obj_t *c) override {
        list_ = box(c, 0, 0, kScreenW, kContentH);
        lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(list_, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_style_pad_all(list_, 4, 0);
        lv_obj_set_style_pad_row(list_, 2, 0);
        lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
        rows_.clear();
        values_.clear();
        for (const auto &t : morse::exchange_types()) {
            lv_obj_t *row = lv_obj_create(list_);
            lv_obj_remove_style_all(row);
            lv_obj_set_size(row, kScreenW - 8, 24);
            lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_t *n = label(row, t.name, font::body(), color::text());
            lv_obj_align(n, LV_ALIGN_LEFT_MID, 10, 0);
            lv_obj_t *v = label(row, "", font::body(), color::accent());
            lv_obj_align(v, LV_ALIGN_RIGHT_MID, -10, 0);
            rows_.push_back(row);
            values_.push_back(v);
        }
        refresh();
        select(sel_);
    }

    bool on_key(const KeyEvent &ev) override {
        switch (ev.key) {
            case platform::K_UP: select(sel_ - 1); return true;
            case platform::K_DOWN: select(sel_ + 1); return true;
            case platform::K_LEFT:
            case platform::K_RIGHT:
            case platform::K_ENTER:
                app->settings().exchanges ^= 1 << sel_;
                app->settings_changed();
                refresh();
                return true;
            default: return false;
        }
    }

private:
    void refresh() {
        for (size_t i = 0; i < values_.size(); ++i) {
            lv_label_set_text(values_[i], ((app->settings().exchanges >> i) & 1) ? "On" : "Off");
        }
    }
    void select(int i) {
        sel_ = std::clamp(i, 0, static_cast<int>(rows_.size()) - 1);
        for (size_t k = 0; k < rows_.size(); ++k) set_focused(rows_[k], static_cast<int>(k) == sel_);
        lv_obj_scroll_to_view(rows_[sel_], LV_ANIM_OFF);
    }

    std::vector<lv_obj_t *> rows_, values_;
    lv_obj_t *list_ = nullptr;
    int sel_ = 0;
};

// ------------------------------------------------------------ my station
class StationScreen : public Screen {
public:
    std::string title() const override { return "My station"; }
    bool wants_text() const override { return true; }
    std::string hints() const override { return "Type  Up/Down field  Enter save  Esc"; }

    void build(lv_obj_t *c) override {
        auto &s = app->settings();
        vals_ = {s.my_call, s.my_name, s.my_state};
        const char *names[] = {"Call", "Name", "State or section"};
        rows_.clear();
        values_.clear();
        for (int i = 0; i < 3; ++i) {
            lv_obj_t *row = box(c, 4, 6 + i * 30, kScreenW - 8, 26);
            lv_obj_t *n = label(row, names[i], font::body(), color::text());
            lv_obj_align(n, LV_ALIGN_LEFT_MID, 10, 0);
            lv_obj_t *v = label(row, "", font::body(), color::accent());
            lv_obj_align(v, LV_ALIGN_RIGHT_MID, -10, 0);
            rows_.push_back(row);
            values_.push_back(v);
        }
        lv_obj_t *note = label(c, "Used in POTA and contest practice.", font::small(), color::muted());
        lv_obj_align(note, LV_ALIGN_BOTTOM_LEFT, 12, -6);
        select(0);
    }

    bool on_key(const KeyEvent &ev) override {
        switch (ev.key) {
            case platform::K_UP: select(sel_ - 1); return true;
            case platform::K_DOWN:
            case platform::K_TAB: select(sel_ + 1); return true;
            case platform::K_ENTER: save(); app->pop(); return true;
            case platform::K_BACKSPACE:
                if (!vals_[sel_].empty()) vals_[sel_].pop_back();
                refresh();
                return true;
            default: break;
        }
        if (ev.key > 32 && ev.key < 127 && vals_[sel_].size() < 12) {
            char ch = static_cast<char>(ev.key);
            if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 32);
            vals_[sel_] += ch;
            refresh();
            return true;
        }
        return false;
    }

private:
    void save() {
        auto &s = app->settings();
        s.my_call = vals_[0];
        s.my_name = vals_[1];
        s.my_state = vals_[2];
        app->settings_changed();
    }
    void refresh() {
        for (int i = 0; i < 3; ++i) {
            lv_label_set_text(values_[i], (vals_[i] + (i == sel_ ? "_" : "")).c_str());
        }
    }
    void select(int i) {
        sel_ = std::clamp(i, 0, 2);
        for (int k = 0; k < 3; ++k) set_focused(rows_[k], k == sel_);
        refresh();
    }

    std::vector<std::string> vals_;
    std::vector<lv_obj_t *> rows_, values_;
    int sel_ = 0;
};


// ------------------------------------------------------------ POTA read-along
// Whole POTA runs to listen to, with the text shown as it plays. Each
// station has its own tone and speed, as on the air.
class PotaListenScreen : public Screen {
public:
    PotaListenScreen() : rng_(std::random_device{}()) {}
    std::string title() const override { return "POTA QSOs"; }
    std::string hints() const override { return "Space pause  Tab hide  Z/C line  Enter next  D update"; }

    void build(lv_obj_t *c) override {
        head_ = label(c, "", font::small(), color::muted());
        lv_label_set_long_mode(head_, LV_LABEL_LONG_DOT);
        lv_obj_set_size(head_, kScreenW - 16, 15);
        lv_obj_align(head_, LV_ALIGN_TOP_LEFT, 8, 2);
        list_ = box(c, 0, 18, kScreenW, kContentH - 18);
        lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(list_, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_style_pad_hor(list_, 8, 0);
        lv_obj_set_style_pad_row(list_, 1, 0);
        lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
        if (!started_) {
            started_ = true;
            store_.load();
            // The list that comes with the app, for before the first time online.
            morse::ActivatorStore bundled(app->data_dir() + "/pota/activators.txt");
            bundled.load();
            store_.add_missing(bundled.all());
            // Refresh the activator list from the live spots, if online.
            fetch_.start(morse::pota_spots_url(), 15);
            new_run();
        } else {
            show_lines();
        }
    }

    bool on_key(const KeyEvent &ev) override {
        switch (ev.key) {
            case ' ':
                paused_ = !paused_;
                if (paused_) {
                    app->engine().stop_playback();
                } else {
                    queue_from(std::max(0, current_));
                }
                update_head();
                return true;
            case platform::K_TAB:
                hidden_ = !hidden_;
                show_lines();
                return true;
            case platform::K_LEFT:
                queue_from(std::max(0, current_ - 1));
                return true;
            case platform::K_RIGHT:
                queue_from(std::min(static_cast<int>(run_.size()) - 1, current_ + 1));
                return true;
            case platform::K_ENTER:
                new_run();
                return true;
            case 'D':
                if (!fetch_.busy()) {
                    fetch_.start(morse::pota_spots_url(), 15);
                    note_ = "Downloading activators...";
                    update_head();
                }
                return true;
            default: return false;
        }
    }

    void tick() override {
        if (fetch_.finished()) {
            if (fetch_.ok()) {
                auto spots = morse::parse_pota_spots(fetch_.body());
                if (!spots.empty()) {
                    store_.merge(spots);
                    store_.save();
                    morse::log::info("pota: %zu spots, %zu activators kept", spots.size(), store_.all().size());
                }
                note_ = std::to_string(spots.size()) + " on air now, " + std::to_string(store_.all().size()) +
                        " activators saved for offline";
            } else {
                morse::log::info("pota: spots not fetched: %s", fetch_.error().c_str());
                note_ = "Offline: using " + std::to_string(store_.all().size()) + " saved activators";
            }
            note_until_ = App::millis() + 5000;
            update_head();
        }
        if (note_until_ && App::millis() >= note_until_) {
            note_until_ = 0;
            note_.clear();
            update_head();
        }
        if (paused_) return;
        auto &eng = app->engine();
        const int m = eng.last_marker();
        if (m >= 0 && m != current_) {
            current_ = m;
            show_lines();
        }
        if (!eng.playing() && current_ >= static_cast<int>(run_.size()) - 1) {
            // A pause between parks, then the next one.
            if (!gap_until_) gap_until_ = App::millis() + 3000;
            if (App::millis() >= gap_until_) new_run();
        }
    }

private:
    void new_run() {
        gap_until_ = 0;
        paused_ = false;
        const auto &all = store_.all();
        live_ = !all.empty();
        act_ = live_ ? all[std::uniform_int_distribution<size_t>(0, all.size() - 1)(rng_)]
                     : morse::random_activator(rng_);
        run_ = morse::make_pota_run(act_, rng_);
        // Each hunter gets its own tone and speed.
        voices_.clear();
        for (int i = 0; i < 8; ++i) {
            voices_.push_back({i == 0 ? 0 : std::uniform_int_distribution<int>(-150, 200)(rng_),
                               i == 0 ? 0 : std::uniform_int_distribution<int>(-4, 3)(rng_)});
        }
        update_head();
        queue_from(0);
    }

    void queue_from(int line) {
        auto &eng = app->engine();
        eng.stop_playback();
        paused_ = false;
        current_ = line;
        eng.play_silence(400);
        for (int i = line; i < static_cast<int>(run_.size()); ++i) {
            const auto &l = run_[i];
            const auto &v = voices_[std::min<size_t>(l.who, voices_.size() - 1)];
            eng.play_marker(i);
            eng.play_text_as(l.text, v.first, v.second);
            eng.play_silence(l.who == 0 ? 900 : 700);
        }
        show_lines();
    }

    void update_head() {
        std::string h = act_.call + " at " + act_.ref;
        if (!act_.park.empty()) h += " " + act_.park;
        if (!live_) h += " (made up; online for real parks)";
        if (paused_) h = "Paused. " + h;
        if (!note_.empty()) h = note_;
        lv_label_set_text(head_, h.c_str());
    }

    void show_lines() {
        lv_obj_clean(list_);
        lv_obj_t *cur = nullptr;
        for (int i = 0; i < static_cast<int>(run_.size()) && i <= std::max(current_, 0); ++i) {
            const auto &l = run_[i];
            std::string t = (l.who == 0 ? "A " : "H ") + l.call + ": " + (hidden_ && i == current_ ? "..." : l.text);
            lv_obj_t *lb = label(list_, t.c_str(), font::body(),
                                 i == current_ ? color::accent() : (l.who == 0 ? color::text() : color::muted()));
            lv_label_set_long_mode(lb, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(lb, kScreenW - 16);
            if (i == current_) cur = lb;
        }
        if (cur) lv_obj_scroll_to_view(cur, LV_ANIM_OFF);
    }

    std::mt19937 rng_;
    morse::ActivatorStore store_;
    morse::AsyncFetch fetch_;
    morse::Activator act_;
    std::vector<morse::QsoLine> run_;
    std::vector<std::pair<int, int>> voices_;  // tone offset Hz, speed offset WPM
    int current_ = -1;
    uint32_t gap_until_ = 0, note_until_ = 0;
    std::string note_;
    bool started_ = false, paused_ = false, hidden_ = false, live_ = false;
    lv_obj_t *head_ = nullptr, *list_ = nullptr;
};

}  // namespace

std::unique_ptr<Screen> make_pota_listen_screen() { return std::make_unique<PotaListenScreen>(); }

std::unique_ptr<Screen> make_exchange_screen(bool send, const std::string &type) {
    return std::make_unique<ExchangeScreen>(send, type);
}
std::unique_ptr<Screen> make_exchange_types_screen() { return std::make_unique<ExchangeTypesScreen>(); }
std::unique_ptr<Screen> make_station_screen() { return std::make_unique<StationScreen>(); }

}  // namespace ui
