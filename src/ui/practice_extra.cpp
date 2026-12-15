// SPDX-License-Identifier: GPL-3.0-or-later
// More practice: fist analysis, the callsign sprint, and your own lists.
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <random>
#include <string>
#include <vector>

#include "core/custom_lists.h"
#include "core/exchange.h"
#include "core/fist.h"
#include "core/log.h"
#include "ui/app.h"
#include "ui/theme.h"

namespace ui {

using platform::KeyEvent;

namespace {

// ------------------------------------------------------------ fist analysis
// Key anything; the dit and dah lengths and the gaps are measured against
// the standard, with a chart of mark lengths and the biggest problem first.
class FistScreen : public Screen {
public:
    std::string title() const override { return "Fist analysis"; }
    bool wants_text() const override { return true; }
    bool keyboard_keying() const override { return true; }
    std::string hints() const override { return "Key freely  Tab start over  Esc back"; }

    void build(lv_obj_t *c) override {
        text_ = label(c, "", font::body(), color::text());
        lv_label_set_long_mode(text_, LV_LABEL_LONG_DOT);
        lv_obj_set_size(text_, kScreenW - 16, 17);
        lv_obj_align(text_, LV_ALIGN_TOP_LEFT, 8, 2);
        stats_ = label(c, "", font::small(), color::text());
        lv_obj_set_width(stats_, 150);
        lv_obj_align(stats_, LV_ALIGN_TOP_LEFT, 8, 22);
        chart_ = box(c, 166, 22, 146, 60);
        cap_ = label(c, "", font::small(), color::muted());
        lv_obj_align(cap_, LV_ALIGN_TOP_LEFT, 166, 84);
        tip_ = label(c, "", font::small(), color::accent());
        lv_label_set_long_mode(tip_, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(tip_, kScreenW - 16);
        lv_obj_align(tip_, LV_ALIGN_TOP_LEFT, 8, 100);
        app->engine().take_key_edges();
        app->engine().reset_decoder();
        show();
    }

    bool on_key(const KeyEvent &ev) override {
        if (ev.key == platform::K_TAB) {
            edges_.clear();
            decoded_.clear();
            app->engine().reset_decoder();
            show();
            return true;
        }
        return ev.key < 0x100 && ev.key != platform::K_ENTER;  // letters are keying keys here
    }

    void tick() override {
        auto e = app->engine().take_key_edges();
        const std::string d = app->engine().take_decoded();
        if (e.empty() && d.empty()) return;
        for (auto &x : e) edges_.push_back({x.down, x.ms});
        if (edges_.size() > 3000) edges_.erase(edges_.begin(), edges_.begin() + 1000);
        decoded_ += d;
        if (decoded_.size() > 60) decoded_.erase(0, decoded_.size() - 60);
        const uint32_t now = App::millis();
        if (now - shown_ms_ > 400) show();
    }

private:
    void show() {
        shown_ms_ = App::millis();
        if (decoded_.empty()) {
            lv_label_set_text(text_, "Send anything: CQ, your call, a sentence...");
        } else {
            // Show the newest text: drop whole characters from the front until it fits on the line.
            const lv_font_t *f = font::body();
            const int32_t max_w = kScreenW - 16;
            size_t start = 0;
            while (start < decoded_.size() &&
                   lv_text_get_width(decoded_.c_str() + start, decoded_.size() - start, f, 0) > max_w)
                ++start;
            lv_label_set_text(text_, decoded_.c_str() + start);
        }
        const auto st = morse::analyse_fist(edges_);
        lv_obj_clean(chart_);
        if (!st.enough()) {
            char b[160];
            std::snprintf(b, sizeof(b), "%d dits, %d dahs so far.\nNeed 5 of each.", st.dits, st.dahs);
            lv_label_set_text(stats_, b);
            lv_label_set_text(cap_, "");
            lv_label_set_text(tip_, app->settings().keyer == morse::KeyerMode::Straight || app->settings().keyboard_keying == 3
                                        ? "Your real fist: every dit, dah and gap is yours."
                                        : "Paddles time dits and dahs for you. Keyer mode Straight (Settings > Keyer and keys) shows your own.");
            return;
        }
        char b[200];
        std::snprintf(b, sizeof(b),
                      "%.0f WPM, dit %.0f ms\nDah:dit %.1f : 1  (3)\nEven: dits %.0f%%, dahs %.0f%%\nGaps %.1f %.1f %.1f (1 3 7)",
                      st.wpm, st.dit_ms, st.ratio, std::max(0.0, 100 - st.dit_spread * 100),
                      std::max(0.0, 100 - st.dah_spread * 100), st.element_gap, st.letter_gap, st.word_gap);
        lv_label_set_text(stats_, b);
        // Chart: how long each mark was, in dits; ideal at 1 and 3.
        const int bins = static_cast<int>(st.mark_bins.size());
        const int peak = std::max(1, *std::max_element(st.mark_bins.begin(), st.mark_bins.end()));
        const int bw = 146 / bins;
        for (int ideal : {1, 3}) {
            lv_obj_t *m = box(chart_, static_cast<int>(ideal / morse::FistStats::kBinDits) * bw, 0, 1, 60);
            lv_obj_set_style_bg_color(m, color::muted(), 0);
            lv_obj_set_style_bg_opa(m, LV_OPA_COVER, 0);
        }
        for (int i = 0; i < bins; ++i) {
            const int h = st.mark_bins[i] * 58 / peak;
            if (h <= 0) continue;
            lv_obj_t *bar = box(chart_, i * bw, 60 - h, std::max(1, bw - 1), h);
            lv_obj_set_style_bg_color(bar, color::accent(), 0);
            lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        }
        lv_label_set_text(cap_, "marks: 1 and 3 dits");
        lv_label_set_text(tip_, st.tips.empty() ? "" : st.tips[0].c_str());
    }

    std::vector<morse::Edge> edges_;
    std::string decoded_;
    uint32_t shown_ms_ = 0;
    lv_obj_t *text_ = nullptr, *stats_ = nullptr, *chart_ = nullptr, *cap_ = nullptr, *tip_ = nullptr;
};

// ------------------------------------------------------------ callsign sprint
// 20 callsigns. Each one right speeds the next up by 2 WPM; a miss slows it
// down by 2. Score: callsigns right and the top speed reached.
class SprintScreen : public Screen {
public:
    SprintScreen() : rng_(std::random_device{}()) {}
    std::string title() const override { return "Callsign sprint"; }
    bool wants_text() const override { return true; }
    std::string hints() const override { return "Type the call  Enter check  Tab replay  Esc"; }

    void build(lv_obj_t *c) override {
        info_ = label(c, "", font::small(), color::muted());
        lv_obj_align(info_, LV_ALIGN_TOP_LEFT, 8, 3);
        speed_ = label(c, "", font::small(), color::accent());
        lv_obj_align(speed_, LV_ALIGN_TOP_RIGHT, -8, 3);
        typed_ = label(c, "", font::xlarge(), color::text());
        lv_obj_align(typed_, LV_ALIGN_CENTER, 0, -14);
        result_ = label(c, "", font::body(), color::muted());
        lv_label_set_long_mode(result_, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(result_, kScreenW - 16);
        lv_obj_set_style_text_align(result_, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(result_, LV_ALIGN_BOTTOM_MID, 0, -6);
        if (!started_) {
            started_ = true;
            wpm_ = app->settings().char_wpm;
            load_best();
            next();
        } else {
            show();
        }
    }

    bool on_key(const KeyEvent &ev) override {
        if (ev.key == platform::K_TAB) {
            play();
            return true;
        }
        if (ev.key == platform::K_ENTER) {
            if (done_) {
                round_ = right_ = 0;
                top_ = 0;
                done_ = false;
                wpm_ = app->settings().char_wpm;
                next();
            } else if (checked_) {
                next();
            } else {
                check();
            }
            return true;
        }
        if (checked_ || done_) return false;
        if (ev.key == platform::K_BACKSPACE) {
            if (!typed_text_.empty()) typed_text_.pop_back();
        } else if (ev.key > 32 && ev.key < 127 && typed_text_.size() < 12) {
            char ch = static_cast<char>(ev.key);
            if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 32);
            typed_text_ += ch;
        } else {
            return false;
        }
        show();
        return true;
    }

private:
    static constexpr int kRounds = 20;

    void play() {
        auto &eng = app->engine();
        eng.stop_playback();
        eng.play_silence(300);
        eng.play_text_at(call_, wpm_);
    }

    void next() {
        if (round_ >= kRounds) {
            finish();
            return;
        }
        ++round_;
        checked_ = false;
        typed_text_.clear();
        call_ = std::uniform_int_distribution<int>(0, 2)(rng_) ? morse::random_us_call(rng_) : morse::random_dx_call(rng_);
        top_ = std::max(top_, wpm_);
        lv_obj_set_style_text_color(typed_, color::text(), 0);
        lv_label_set_text(result_, "");
        play();
        show();
    }

    void check() {
        checked_ = true;
        const bool ok = typed_text_ == call_;
        if (ok) ++right_;
        lv_obj_set_style_text_color(typed_, ok ? color::good() : color::bad(), 0);
        lv_label_set_text(typed_, typed_text_.empty() ? "-" : typed_text_.c_str());
        const std::string r = ok ? "Right. +2 WPM.  Enter for the next" : "It was " + call_ + ". -2 WPM.  Enter for the next";
        lv_label_set_text(result_, r.c_str());
        wpm_ = std::clamp(wpm_ + (ok ? 2 : -2), 5, 60);
        show_info();
    }

    void finish() {
        done_ = true;
        auto &eng = app->engine();
        eng.stop_playback();
        const bool record = right_ > best_right_ || (right_ == best_right_ && top_ > best_wpm_);
        if (record) {
            best_right_ = right_;
            best_wpm_ = top_;
            save_best();
        }
        char b[160];
        std::snprintf(b, sizeof(b), "%d of %d right, top speed %d WPM.%s\nEnter to sprint again", right_, kRounds, top_,
                      record ? " A new best!" : "");
        lv_label_set_text(typed_, record ? "Best!" : "Done");
        lv_obj_set_style_text_color(typed_, color::accent(), 0);
        lv_label_set_text(result_, b);
        morse::log::info("sprint: %d/%d, top %d WPM", right_, kRounds, top_);
        show_info();
    }

    void show() {
        if (!checked_ && !done_) lv_label_set_text(typed_, (typed_text_ + "_").c_str());
        show_info();
    }

    void show_info() {
        char b[96];
        std::snprintf(b, sizeof(b), "Call %d of %d   %d right   best %d (%d WPM)", std::min(round_, kRounds), kRounds,
                      right_, best_right_, best_wpm_);
        lv_label_set_text(info_, b);
        lv_label_set_text(speed_, (std::to_string(wpm_) + " WPM").c_str());
    }

    std::string best_path() const {
        const std::string &s = app->settings_path();
        const size_t slash = s.rfind('/');
        return (slash == std::string::npos ? std::string(".") : s.substr(0, slash)) + "/sprint_best.txt";
    }
    void load_best() {
        std::ifstream in(best_path());
        in >> best_right_ >> best_wpm_;
    }
    void save_best() {
        std::ofstream out(best_path());
        out << best_right_ << ' ' << best_wpm_ << '\n';
    }

    std::mt19937 rng_;
    std::string call_, typed_text_;
    int wpm_ = 20, top_ = 0, round_ = 0, right_ = 0, best_right_ = 0, best_wpm_ = 0;
    bool started_ = false, checked_ = false, done_ = false;
    lv_obj_t *info_ = nullptr, *speed_ = nullptr, *typed_ = nullptr, *result_ = nullptr;
};

// ------------------------------------------------------------ list editor
// Type an item and Enter to add it; Backspace on an empty line removes the
// last item. Saved after every change.
class ListEditorScreen : public Screen {
public:
    explicit ListEditorScreen(morse::CustomList list) : list_(std::move(list)) {}
    std::string title() const override { return "Edit: " + list_.name; }
    bool wants_text() const override { return true; }
    std::string hints() const override { return "Enter add  Bksp on empty: undo  Esc done"; }

    void build(lv_obj_t *c) override {
        items_ = box(c, 0, 0, kScreenW, kContentH - 26);
        lv_obj_add_flag(items_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(items_, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_style_pad_hor(items_, 8, 0);
        lv_obj_set_style_pad_top(items_, 2, 0);
        lv_obj_set_flex_flow(items_, LV_FLEX_FLOW_COLUMN);
        input_ = label(c, "", font::title(), color::accent());
        lv_label_set_long_mode(input_, LV_LABEL_LONG_DOT);
        lv_obj_set_size(input_, kScreenW - 16, 20);
        lv_obj_align(input_, LV_ALIGN_BOTTOM_LEFT, 8, -3);
        refresh();
    }

    bool on_key(const KeyEvent &ev) override {
        if (ev.key == platform::K_ENTER) {
            if (!line_.empty()) {
                list_.items.push_back(line_);
                line_.clear();
                save();
            }
        } else if (ev.key == platform::K_BACKSPACE) {
            if (!line_.empty()) {
                line_.pop_back();
            } else if (!list_.items.empty()) {
                list_.items.pop_back();
                save();
            }
        } else if (ev.key >= 32 && ev.key < 127 && line_.size() < 40) {
            char ch = static_cast<char>(ev.key);
            if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 32);
            line_ += ch;
        } else {
            return false;
        }
        refresh();
        return true;
    }

private:
    void save() {
        if (!morse::save_custom_list(list_)) morse::log::info("lists: could not save %s", list_.path.c_str());
    }
    void refresh() {
        lv_obj_clean(items_);
        lv_obj_t *last = nullptr;
        if (list_.items.empty()) {
            label(items_, "Empty. Type a word, phrase or callsign, then Enter.", font::small(), color::muted());
        }
        for (const auto &i : list_.items) {
            last = label(items_, i.c_str(), font::body(), color::text());
            lv_label_set_long_mode(last, LV_LABEL_LONG_DOT);
            lv_obj_set_size(last, kScreenW - 16, 17);
        }
        if (last) lv_obj_scroll_to_view(last, LV_ANIM_OFF);
        lv_label_set_text(input_, ("> " + line_ + "_").c_str());
    }

    morse::CustomList list_;
    std::string line_;
    lv_obj_t *items_ = nullptr, *input_ = nullptr;
};

// ------------------------------------------------------------ your lists
class CustomListsScreen : public Screen {
public:
    explicit CustomListsScreen(std::string use) : use_(std::move(use)) {}
    std::string title() const override { return "Your lists"; }
    std::string hints() const override { return "Enter use  E edit  N new list  Esc back"; }

    void build(lv_obj_t *c) override {
        lists_ = morse::load_custom_lists();
        list_ = box(c, 0, 0, kScreenW, kContentH);
        lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(list_, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_style_pad_all(list_, 4, 0);
        lv_obj_set_style_pad_row(list_, 2, 0);
        lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
        rows_.clear();
        for (const auto &l : lists_) add_row(l.name, std::to_string(l.items.size()) + " items");
        add_row("New list", "type it here");
        lv_obj_t *note = label(list_, "Or copy .txt files (one item per line) to ~/morse-lists", font::small(),
                               color::muted());
        lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(note, kScreenW - 16);
        select(sel_);
    }

    bool on_key(const KeyEvent &ev) override {
        const int n = static_cast<int>(rows_.size());
        switch (ev.key) {
            case platform::K_UP: select(sel_ - 1); return true;
            case platform::K_DOWN: select(sel_ + 1); return true;
            case 'N': new_list(); return true;
            case 'E':
                if (sel_ < static_cast<int>(lists_.size())) app->push(std::make_unique<ListEditorScreen>(lists_[sel_]));
                return true;
            case platform::K_ENTER:
                if (sel_ == n - 1) {
                    new_list();
                } else if (lists_[sel_].items.empty()) {
                    app->push(std::make_unique<ListEditorScreen>(lists_[sel_]));
                } else {
                    app->set_custom(lists_[sel_].name, lists_[sel_].items);
                    const DrillMode m = use_ == "listen" ? DrillMode::MorseVoice
                                        : use_ == "send" ? DrillMode::Send
                                                         : DrillMode::HeadCopy;
                    app->push(make_drill_screen(m, Pool::Custom));
                }
                return true;
            default: return false;
        }
    }

private:
    void new_list() {
        morse::CustomList l;
        l.name = morse::new_list_name();
        l.path = morse::custom_lists_dir() + "/" + l.name + ".txt";
        morse::save_custom_list(l);
        sel_ = static_cast<int>(lists_.size());  // where it will appear (sorted by name)
        app->push(std::make_unique<ListEditorScreen>(l));
    }

    void add_row(const std::string &name, const std::string &note) {
        lv_obj_t *row = lv_obj_create(list_);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, kScreenW - 8, 24);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *t = label(row, name.c_str(), font::body(), color::text());
        lv_label_set_long_mode(t, LV_LABEL_LONG_DOT);
        lv_obj_set_size(t, kScreenW - 120, 18);
        lv_obj_align(t, LV_ALIGN_LEFT_MID, 8, 0);
        lv_obj_t *m = label(row, note.c_str(), font::small(), color::muted());
        lv_obj_align(m, LV_ALIGN_RIGHT_MID, -8, 0);
        rows_.push_back(row);
    }

    void select(int i) {
        const int n = static_cast<int>(rows_.size());
        if (n == 0) return;
        sel_ = (i % n + n) % n;
        for (int k = 0; k < n; ++k) set_focused(rows_[k], k == sel_);
        lv_obj_scroll_to_view(rows_[sel_], LV_ANIM_OFF);
    }

    std::string use_;
    std::vector<morse::CustomList> lists_;
    std::vector<lv_obj_t *> rows_;
    lv_obj_t *list_ = nullptr;
    int sel_ = 0;
};

}  // namespace

std::unique_ptr<Screen> make_fist_screen() { return std::make_unique<FistScreen>(); }
std::unique_ptr<Screen> make_sprint_screen() { return std::make_unique<SprintScreen>(); }
std::unique_ptr<Screen> make_custom_lists_screen(const std::string &use) {
    return std::make_unique<CustomListsScreen>(use);
}

}  // namespace ui
