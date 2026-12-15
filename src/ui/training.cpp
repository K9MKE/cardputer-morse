// SPDX-License-Identifier: GPL-3.0-or-later
// Training screens: the drill engine behind Hear and press, Hear and key,
// Hear and say, Morse + voice, New character, Head copy and Send practice,
// plus Copy practice, the Koch lesson picker and Progress.
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "core/koch.h"
#include "core/log.h"
#include "core/morse_table.h"
#include "core/trainer.h"
#include "ui/app.h"
#include "ui/theme.h"

namespace ui {

using platform::KeyEvent;

namespace {

std::string pattern_text(const std::string &item) {
    std::string out;
    for (const auto &tok : morse::tokenize(item)) {
        const char *p = morse::pattern_for(tok);
        if (!p) continue;
        if (!out.empty()) out += "   ";
        // Space the elements so a dah reads as its own mark: "- . -".
        for (const char *q = p; *q; ++q) {
            if (q != p) out += ' ';
            out += *q;
        }
    }
    return out;
}

std::string join(const std::vector<std::string> &v, const char *sep) {
    std::string s;
    for (const auto &x : v) {
        if (!s.empty()) s += sep;
        s += x;
    }
    return s;
}

// ------------------------------------------------------------ drill
class DrillScreen : public Screen {
public:
    DrillScreen(DrillMode mode, Pool pool) : mode_(mode), pool_kind_(pool) {}

    std::string title() const override {
        switch (mode_) {
            case DrillMode::HearPress: return "Hear and press";
            case DrillMode::HearKey: return "Hear and key";
            case DrillMode::HearSay: return "Hear and say";
            case DrillMode::MorseVoice: return "Morse + voice";
            case DrillMode::NewChar: return "Lesson " + std::to_string(app ? app->settings().koch_lesson : 0);
            case DrillMode::HeadCopy: return "Head copy";
            case DrillMode::Send: return "Send practice";
        }
        return "";
    }

    bool wants_text() const override { return true; }
    bool keyboard_keying() const override { return mode_ == DrillMode::HearKey || mode_ == DrillMode::Send; }

    std::string hints() const override {
        switch (mode_) {
            case DrillMode::HearPress: return "Press the letter  Tab replay  Enter skip  Esc";
            case DrillMode::HearKey: return "Key it back  Tab replay  Enter skip  Esc";
            case DrillMode::Send: return "Key the prompt  Enter skip  Esc back";
            case DrillMode::HeadCopy: return "Enter reveal / next  Tab replay  Esc back";
            case DrillMode::NewChar: return "Listen  Enter start drill  Esc back";
            default: return "Space pause  Tab replay  Esc back";
        }
    }

    ~DrillScreen() override {
        if (app) app->set_prefer_words(false);
    }

    void build(lv_obj_t *c) override {
        app->set_prefer_words(pool_kind_ == Pool::Ham);
        info_ = label(c, "", font::small(), color::muted());
        lv_obj_align(info_, LV_ALIGN_TOP_LEFT, 8, 4);
        lv_label_set_long_mode(info_, LV_LABEL_LONG_DOT);
        lv_obj_set_size(info_, 200, 15);
        score_lbl_ = label(c, "", font::small(), color::muted());
        lv_obj_align(score_lbl_, LV_ALIGN_TOP_RIGHT, -8, 4);
        big_ = label(c, "", font::huge(), color::text());
        lv_obj_align(big_, LV_ALIGN_CENTER, 0, -10);
        result_ = label(c, "", font::body(), color::muted());
        lv_obj_align(result_, LV_ALIGN_BOTTOM_MID, 0, -22);
        status_ = label(c, "", font::small(), color::muted());
        lv_obj_align(status_, LV_ALIGN_BOTTOM_MID, 0, -4);

        load_pool();
        if (mode_ == DrillMode::NewChar) {
            start_intro();
        } else {
            next();
        }
    }

    bool on_key(const KeyEvent &ev) override {
        const uint32_t now = App::millis();
        if (!focus_offer_.empty() && (ev.key == platform::K_TAB || ev.key == platform::K_ENTER)) {
            auto offer = std::move(focus_offer_);
            focus_offer_.clear();
            if (ev.key == platform::K_ENTER) {
                app->set_focus(morse::focus_pool(offer, pool_, app->progress()));
                app->push(make_focus_menu());
            } else {
                set_status("");
                next();
            }
            return true;
        }
        if (ev.key == platform::K_TAB) {
            if (lesson_passed_) {
                lesson_passed_ = false;  // keep going on this lesson
                next();
                return true;
            }
            replay();
            return true;
        }
        if (ev.key == ' ' && (mode_ == DrillMode::HearSay || mode_ == DrillMode::MorseVoice)) {
            paused_ = !paused_;
            if (paused_) app->engine().stop_playback();
            set_status(paused_ ? "Paused. Space to go on." : "");
            if (!paused_) next();
            return true;
        }
        if (ev.key == platform::K_ENTER) {
            if (lesson_passed_) {
                app->settings().koch_lesson++;
                app->settings_changed();
                lesson_passed_ = false;
                score_reset();
                load_pool();
                if (mode_ == DrillMode::HearPress || mode_ == DrillMode::HearKey) {
                    mode_after_intro_ = mode_;
                    mode_ = DrillMode::NewChar;
                    start_intro();
                }
                return true;
            }
            if (mode_ == DrillMode::NewChar) {
                mode_ = mode_after_intro_;
                app->refresh_hints();
                next();
                return true;
            }
            if (mode_ == DrillMode::HeadCopy) {
                if (state_ == State::Answer) {
                    reveal(true);
                    set_status("Enter for the next one");
                    state_ = State::WaitNext;
                } else if (state_ == State::WaitNext || state_ == State::Feedback) {
                    next();
                }
                return true;
            }
            next();  // skip
            return true;
        }
        if (mode_ == DrillMode::HearPress && state_ == State::Answer && ev.key > 32 && ev.key < 127) {
            const std::string typed(1, static_cast<char>(ev.key));
            answer(typed == item_, now - answer_from_, typed);
            return true;
        }
        return false;
    }

    void tick() override {
        const uint32_t now = App::millis();
        auto &eng = app->engine();
        if (paused_) return;

        switch (state_) {
            case State::Playing:
                if (eng.playing()) break;
                answer_from_ = now;
                if (mode_ == DrillMode::HearPress) {
                    state_ = State::Answer;
                    set_status("Which character?");
                } else if (mode_ == DrillMode::HearKey) {
                    state_ = State::Answer;
                    eng.take_decoded();
                    eng.reset_decoder();
                    keyed_.clear();
                    set_status("Key it back");
                } else if (mode_ == DrillMode::HeadCopy) {
                    state_ = State::Answer;
                    set_status("Copy it in your head, then Enter");
                } else if (mode_ == DrillMode::HearSay) {
                    state_ = State::Think;
                    set_status("Say it");
                } else if (mode_ == DrillMode::MorseVoice) {
                    state_ = State::Think;
                }
                break;

            case State::Think: {
                // A clear gap between the Morse and the spoken answer.
                const uint32_t think = mode_ == DrillMode::MorseVoice
                                           ? 900
                                           : (app->settings().answer_timeout_s ? app->settings().answer_timeout_s * 1000u : 2000u);
                if (now - answer_from_ >= think) {
                    reveal(true);
                    state_ = State::Feedback;
                    feedback_until_ = 0;
                }
                break;
            }

            case State::Answer:
                if (mode_ == DrillMode::HearKey || mode_ == DrillMode::Send) poll_keying(now);
                if (state_ == State::Answer && timeout_ms() && now - answer_from_ > timeout_ms() &&
                    eng.current_pattern().empty() && keyed_.empty()) {
                    answer(false, 0, "");
                }
                break;

            case State::Feedback:
                // Wait for the replay and speech to finish, then a short pause.
                if (eng.playing()) {
                    feedback_until_ = 0;
                    break;
                }
                if (!feedback_until_) feedback_until_ = now + (last_ok_ ? 500 : 900);
                if (now >= feedback_until_ && !lesson_passed_ && focus_offer_.empty()) next();
                break;

            case State::Intro:
                if (eng.playing()) break;
                if (intro_left_ > 0) {
                    --intro_left_;
                    // A pause before each play (after the first) so the
                    // character can sink in. Adjustable in Settings.
                    if (!intro_first_) eng.play_silence(app->settings().intro_pause_tenths * 100);
                    intro_first_ = false;
                    play_item();
                    eng.play_silence(600);
                    app->speak(item_, true);
                } else {
                    set_status("Enter to drill it");
                }
                break;

            case State::WaitNext:
                break;
        }
    }

private:
    enum class State { Playing, Think, Answer, Feedback, Intro, WaitNext };

    void load_pool() {
        switch (pool_kind_) {
            case Pool::Koch: pool_ = app->koch_pool(); break;
            case Pool::Letters:
                pool_.clear();
                for (char c = 'A'; c <= 'Z'; ++c) pool_.emplace_back(1, c);
                for (char c = '0'; c <= '9'; ++c) pool_.emplace_back(1, c);
                break;
            case Pool::Common: pool_ = app->common_words(); break;
            case Pool::Ham: pool_ = app->ham_words(); break;
            case Pool::Focus: pool_ = app->focus(); break;
            case Pool::Custom: pool_ = app->custom(); break;
        }
        if (pool_.empty()) pool_ = {"E", "T"};
        words_ = pool_kind_ == Pool::Common || pool_kind_ == Pool::Ham || pool_kind_ == Pool::Custom;
        std::string info;
        if (pool_kind_ == Pool::Koch) {
            info = "Lesson " + std::to_string(app->settings().koch_lesson) + ": " + join(pool_, " ");
        } else if (pool_kind_ == Pool::Letters) {
            info = "Letters and numbers";
        } else if (pool_kind_ == Pool::Focus) {
            info = "Focus: " + join(pool_, " ");
        } else if (pool_kind_ == Pool::Custom) {
            info = "Your list: " + app->custom_name();
        } else {
            info = pool_kind_ == Pool::Common ? "Common words" : "Ham words and Q codes";
        }
        lv_label_set_text(info_, info.c_str());
        update_score();
    }

    // Adaptive picking for characters; words are uniform.
    std::string pick() { return app->picker().pick(pool_, words_ ? nullptr : &app->progress()); }

    void start_intro() {
        item_ = pool_.back();  // the newest Koch character
        state_ = State::Intro;
        intro_left_ = app->settings().intro_repeats;
        intro_first_ = true;
        lv_label_set_text(big_, item_.c_str());
        lv_obj_set_style_text_color(big_, color::accent(), 0);
        lv_label_set_text(result_, pattern_text(item_).c_str());
        lv_obj_set_style_text_color(result_, color::muted(), 0);
        set_status("New character");
        app->refresh_hints();
    }

    void next() {
        if (paused_) return;
        auto &eng = app->engine();
        eng.stop_playback();
        item_ = pick();
        keyed_.clear();
        replays_left_ = app->settings().repeat_on_miss;
        lv_obj_set_style_text_color(big_, color::text(), 0);
        lv_label_set_text(result_, "");
        if (mode_ == DrillMode::Send) {
            lv_label_set_text(big_, item_.c_str());
            state_ = State::Answer;
            answer_from_ = App::millis();
            eng.take_decoded();
            eng.reset_decoder();
            set_status("Key it");
            return;
        }
        lv_label_set_text(big_, mode_ == DrillMode::MorseVoice && app->settings().show_character ? "" : "?");
        play_item();
        state_ = State::Playing;
        set_status("Listen");
    }

    void play_item() {
        app->engine().play_text(item_);
    }

    void replay() {
        if (mode_ == DrillMode::Send) return;
        auto &eng = app->engine();
        eng.stop_playback();
        play_item();
        if (state_ == State::Answer || state_ == State::Think) {
            state_ = State::Playing;
            keyed_.clear();
        }
    }

    uint32_t timeout_ms() const {
        const int t = app->settings().answer_timeout_s;
        if (!t) return 0;
        if (mode_ == DrillMode::HearKey || mode_ == DrillMode::Send) {
            return t * 1000u + 3000u + static_cast<uint32_t>(item_.size()) * 600u;
        }
        if (mode_ == DrillMode::HeadCopy) return 0;
        return t * 1000u;
    }

    void poll_keying(uint32_t now) {
        auto &eng = app->engine();
        std::string d = eng.take_decoded();
        for (char c : d) {
            if (c != ' ') keyed_ += c;
        }
        const std::string pattern = eng.current_pattern();
        std::string shown = keyed_;
        if (!pattern.empty()) shown += " " + pattern;
        if (!shown.empty()) lv_label_set_text(result_, shown.c_str());
        // Done when we have as many characters as the item (and the key is
        // not mid-character), or the operator left a word gap.
        const size_t want = morse::tokenize(item_).size();
        const bool word_gap = d.find(' ') != std::string::npos && !keyed_.empty();
        if ((keyed_.size() >= want && pattern.empty()) || word_gap) {
            answer(keyed_ == item_, now - answer_from_, keyed_);
        }
    }

    // Show the answer and, if wanted, speak it.
    void reveal(bool force_speech) {
        lv_label_set_text(big_, item_.c_str());
        if (lv_label_get_text(result_)[0] == '\0') lv_label_set_text(result_, pattern_text(item_).c_str());
        auto &eng = app->engine();
        eng.play_silence(150);
        app->speak(item_, force_speech);
    }

    void answer(bool ok, uint32_t ms, const std::string &given) {
        last_ok_ = ok;
        score_.add(ok, ms);
        if (!words_) {
            app->progress().record(item_, ok, ms);
            app->save_progress();
            session_.record(item_, ok);
        }
        morse::log::debug_line("drill %s: %s given '%s' %s %u ms", title().c_str(), item_.c_str(), given.c_str(),
                               ok ? "ok" : "miss", ms);
        lv_label_set_text(big_, item_.c_str());
        auto &eng = app->engine();
        eng.stop_playback();
        char buf[96];
        if (ok) {
            lv_obj_set_style_text_color(big_, color::good(), 0);
            std::snprintf(buf, sizeof(buf), "Correct  %.2f s", ms / 1000.0);
            lv_label_set_text(result_, buf);
            lv_obj_set_style_text_color(result_, color::good(), 0);
            app->speak(item_);
        } else {
            lv_obj_set_style_text_color(big_, color::bad(), 0);
            const std::string pat = pattern_text(item_);
            if (given.empty()) {
                std::snprintf(buf, sizeof(buf), "Time up.  %s", pat.c_str());
            } else {
                std::snprintf(buf, sizeof(buf), "You: %s   It was %s", given.c_str(), pat.c_str());
            }
            lv_label_set_text(result_, buf);
            lv_obj_set_style_text_color(result_, color::bad(), 0);
            // Hear it again, then its name.
            for (int i = 0; i < std::max(1, replays_left_); ++i) {
                eng.play_silence(300);
                play_item();
            }
            app->speak(item_, true);
        }
        update_score();
        set_status("");
        state_ = State::Feedback;
        feedback_until_ = 0;

        if (pool_kind_ == Pool::Koch && (mode_ == DrillMode::HearPress || mode_ == DrillMode::HearKey) &&
            morse::koch_lesson_passed(score_, app->settings().koch_pass_percent) &&
            app->settings().koch_lesson < static_cast<int>(morse::koch_lcwo().chars.size())) {
            lesson_passed_ = true;
            set_status("Lesson passed!  Enter: next lesson   Tab: keep going");
        } else if (!words_ && pool_kind_ != Pool::Focus && app->settings().focus_review && score_.attempts % 10 == 0 &&
                   (mode_ == DrillMode::HearPress || mode_ == DrillMode::HearKey || mode_ == DrillMode::Send)) {
            // Every ten answers, offer a focus lesson on anything missed
            // repeatedly this session.
            auto weak = session_.struggling();
            if (!weak.empty()) {
                session_.clear();
                focus_offer_ = weak;
                set_status(("Trouble with " + join(weak, " ") + ".  Enter: focus  Tab: go on").c_str());
            }
        }
    }

    void score_reset() {
        score_ = {};
        update_score();
    }

    void update_score() {
        char buf[64];
        if (score_.attempts) {
            std::snprintf(buf, sizeof(buf), "%d/%d  %d%%  %.2f s", score_.correct, score_.attempts, score_.percent(),
                          score_.avg_ms() / 1000.0);
        } else {
            buf[0] = '\0';
        }
        lv_label_set_text(score_lbl_, buf);
    }

    void set_status(const char *s) { lv_label_set_text(status_, s); }

    DrillMode mode_;
    DrillMode mode_after_intro_ = DrillMode::HearPress;
    Pool pool_kind_;
    std::vector<std::string> pool_;
    bool words_ = false;
    std::string item_, keyed_;
    State state_ = State::Playing;
    uint32_t answer_from_ = 0, feedback_until_ = 0;
    int intro_left_ = 0;
    bool intro_first_ = true;
    morse::SessionTracker session_;
    std::vector<std::string> focus_offer_;
    int replays_left_ = 1;
    bool last_ok_ = false;
    bool paused_ = false;
    bool lesson_passed_ = false;
    morse::SessionScore score_;
    lv_obj_t *info_ = nullptr, *score_lbl_ = nullptr, *big_ = nullptr, *result_ = nullptr, *status_ = nullptr;
};

// ------------------------------------------------------------ copy practice
// Five-character groups from the Koch pool. Type what you heard, Enter to
// check.
class CopyScreen : public Screen {
public:
    explicit CopyScreen(Pool pool) : pool_kind_(pool) {}
    std::string title() const override { return pool_kind_ == Pool::Focus ? "Focus copy" : "Copy practice"; }
    bool wants_text() const override { return true; }
    std::string hints() const override { return "Type it  Enter check/next  Tab replay  Esc"; }

    void build(lv_obj_t *c) override {
        info_ = label(c, "", font::small(), color::muted());
        lv_obj_align(info_, LV_ALIGN_TOP_LEFT, 8, 4);
        score_ = label(c, "", font::small(), color::muted());
        lv_obj_align(score_, LV_ALIGN_TOP_RIGHT, -8, 4);
        typed_ = label(c, "", font::xlarge(), color::text());
        lv_obj_align(typed_, LV_ALIGN_CENTER, 0, -18);
        result_ = box(c, 0, kContentH / 2 + 6, kScreenW, 34);
        lv_obj_set_flex_flow(result_, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(result_, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(result_, 6, 0);
        status_ = label(c, "", font::small(), color::muted());
        lv_obj_align(status_, LV_ALIGN_BOTTOM_MID, 0, -4);
        if (pool_kind_ == Pool::Focus) {
            pool_ = app->focus();
            lv_label_set_text(info_, ("Focus: " + join(pool_, " ") + ", groups of 5").c_str());
        } else {
            pool_ = app->koch_pool();
            lv_label_set_text(info_, ("Lesson " + std::to_string(app->settings().koch_lesson) + ", groups of 5").c_str());
        }
        if (pool_.empty()) pool_ = {"E", "T"};
        next();
    }

    bool on_key(const KeyEvent &ev) override {
        if (ev.key == platform::K_TAB) {
            if (!focus_offer_.empty()) {
                focus_offer_.clear();
                next();
                return true;
            }
            app->engine().stop_playback();
            app->engine().play_text(group_);
            return true;
        }
        if (ev.key == platform::K_ENTER) {
            if (!focus_offer_.empty()) {
                app->set_focus(morse::focus_pool(focus_offer_, pool_, app->progress()));
                focus_offer_.clear();
                app->push(make_focus_menu());
                return true;
            }
            if (checked_) {
                next();
            } else {
                check();
            }
            return true;
        }
        if (checked_) return false;
        if (ev.key == platform::K_BACKSPACE) {
            if (!typed_text_.empty()) typed_text_.pop_back();
        } else if (ev.key > 32 && ev.key < 127 && typed_text_.size() < 12) {
            typed_text_ += static_cast<char>(ev.key);
        } else {
            return false;
        }
        lv_label_set_text(typed_, (typed_text_ + "_").c_str());
        return true;
    }

private:
    void next() {
        checked_ = false;
        typed_text_.clear();
        sent_.clear();
        group_ = app->picker().group(pool_, 5, &app->progress());
        for (char c : group_) sent_.emplace_back(1, c);
        lv_label_set_text(typed_, "_");
        lv_obj_clean(result_);
        lv_label_set_text(status_, "Listen, then type the group");
        app->engine().stop_playback();
        app->engine().play_silence(300);
        app->engine().play_text(group_);
    }

    void check() {
        checked_ = true;
        lv_label_set_text(typed_, typed_text_.c_str());
        auto ok = morse::compare_copy(sent_, typed_text_);
        int right = 0;
        for (size_t i = 0; i < sent_.size(); ++i) {
            label(result_, sent_[i].c_str(), font::xlarge(), ok[i] ? color::good() : color::bad());
            if (ok[i]) ++right;
            app->progress().record(sent_[i], ok[i], 0);
            session_.record(sent_[i], ok[i]);
        }
        app->save_progress();
        total_ += static_cast<int>(sent_.size());
        correct_ += right;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%d/%d  %d%%", correct_, total_, total_ ? 100 * correct_ / total_ : 0);
        lv_label_set_text(score_, buf);
        lv_label_set_text(status_, right == 5 ? "All five. Enter for the next group" : "Enter for the next group");
        ++groups_;
        if (pool_kind_ != Pool::Focus && app->settings().focus_review && groups_ % 4 == 0) {
            auto weak = session_.struggling();
            if (!weak.empty()) {
                session_.clear();
                focus_offer_ = weak;
                lv_label_set_text(status_, ("Trouble with " + join(weak, " ") + ".  Enter: focus  Tab: go on").c_str());
            }
        }
    }

    std::vector<std::string> pool_, sent_;
    std::string group_, typed_text_;
    bool checked_ = false;
    int total_ = 0, correct_ = 0, groups_ = 0;
    Pool pool_kind_;
    morse::SessionTracker session_;
    std::vector<std::string> focus_offer_;
    lv_obj_t *info_ = nullptr, *score_ = nullptr, *typed_ = nullptr, *result_ = nullptr, *status_ = nullptr;
};

// ------------------------------------------------------------ lesson picker
class LessonPicker : public Screen {
public:
    std::string title() const override { return "Lesson picker"; }
    std::string hints() const override { return "Up/Down pick  Enter choose  Esc back"; }

    void build(lv_obj_t *c) override {
        list_ = box(c, 0, 0, kScreenW, kContentH);
        lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(list_, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_style_pad_all(list_, 4, 0);
        lv_obj_set_style_pad_row(list_, 2, 0);
        lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
        const auto &order = morse::koch_lcwo().chars;
        rows_.clear();
        for (int lesson = 2; lesson <= static_cast<int>(order.size()); ++lesson) {
            lv_obj_t *row = lv_obj_create(list_);
            lv_obj_remove_style_all(row);
            lv_obj_set_size(row, kScreenW - 8, 24);
            lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
            std::string name = "Lesson " + std::to_string(lesson);
            if (lesson == app->settings().koch_lesson) name += "  (current)";
            label(row, name.c_str(), font::body(), color::text());
            lv_obj_align(lv_obj_get_child(row, 0), LV_ALIGN_LEFT_MID, 10, 0);
            std::string adds = lesson == 2 ? "K M" : "adds " + order[lesson - 1];
            lv_obj_t *a = label(row, adds.c_str(), font::body(), color::accent());
            lv_obj_align(a, LV_ALIGN_RIGHT_MID, -10, 0);
            rows_.push_back(row);
        }
        select(app->settings().koch_lesson - 2);
    }

    bool on_key(const KeyEvent &ev) override {
        switch (ev.key) {
            case platform::K_UP: select(sel_ - 1); return true;
            case platform::K_DOWN: select(sel_ + 1); return true;
            case platform::K_LEFT: select(sel_ - 5); return true;
            case platform::K_RIGHT: select(sel_ + 5); return true;
            case platform::K_ENTER:
                app->settings().koch_lesson = sel_ + 2;
                app->settings_changed();
                app->pop();
                return true;
            default: return false;
        }
    }

private:
    void select(int i) {
        sel_ = std::clamp(i, 0, static_cast<int>(rows_.size()) - 1);
        for (size_t k = 0; k < rows_.size(); ++k) set_focused(rows_[k], static_cast<int>(k) == sel_);
        lv_obj_scroll_to_view(rows_[sel_], LV_ANIM_OFF);
    }

    std::vector<lv_obj_t *> rows_;
    lv_obj_t *list_ = nullptr;
    int sel_ = 0;
};

// ------------------------------------------------------------ progress
class ProgressScreen : public Screen {
public:
    std::string title() const override { return "Progress"; }
    std::string hints() const override { return "Up/Down scroll  Esc back"; }

    void build(lv_obj_t *c) override {
        list_ = box(c, 0, 0, kScreenW, kContentH);
        lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_pad_all(list_, 6, 0);
        lv_obj_set_style_pad_row(list_, 1, 0);
        lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);

        struct Row {
            std::string sym;
            morse::CharStat st;
        };
        std::vector<Row> rows;
        for (const auto &[sym, st] : app->progress().all()) rows.push_back({sym, st});
        if (rows.empty()) {
            label(list_, "No answers yet. Try Learn > Hear and press.", font::body(), color::muted());
            return;
        }
        // Weakest first: lowest accuracy, then slowest.
        std::sort(rows.begin(), rows.end(), [](const Row &a, const Row &b) {
            if (a.st.accuracy() != b.st.accuracy()) return a.st.accuracy() < b.st.accuracy();
            return a.st.avg_ms > b.st.avg_ms;
        });
        auto row = [&](const char *c1, const char *c2, const char *c3, const char *c4, const lv_font_t *f,
                       lv_color_t col) {
            lv_obj_t *r = lv_obj_create(list_);
            lv_obj_remove_style_all(r);
            lv_obj_set_size(r, kScreenW - 20, 18);
            const int xs[] = {4, 70, 160, 250};
            const char *cells[] = {c1, c2, c3, c4};
            for (int i = 0; i < 4; ++i) {
                lv_obj_t *l = label(r, cells[i], f, col);
                lv_obj_set_pos(l, xs[i], 0);
            }
        };
        row("Char", "Right", "Avg time", "Tries", font::small(), color::accent());
        for (const auto &r : rows) {
            char pct[16], avg[16], tries[16];
            std::snprintf(pct, sizeof(pct), "%d%%", static_cast<int>(r.st.accuracy() * 100 + 0.5));
            if (r.st.avg_ms > 0) {
                std::snprintf(avg, sizeof(avg), "%.2f s", r.st.avg_ms / 1000.0);
            } else {
                std::snprintf(avg, sizeof(avg), "-");
            }
            std::snprintf(tries, sizeof(tries), "%d", r.st.attempts);
            const lv_color_t col =
                r.st.accuracy() >= 0.9 ? color::good() : (r.st.accuracy() >= 0.7 ? color::text() : color::bad());
            row(r.sym.c_str(), pct, avg, tries, font::body(), col);
        }
    }

    bool on_key(const KeyEvent &ev) override {
        if (ev.key == platform::K_UP) {
            lv_obj_scroll_by_bounded(list_, 0, 40, LV_ANIM_OFF);
            return true;
        }
        if (ev.key == platform::K_DOWN) {
            lv_obj_scroll_by_bounded(list_, 0, -40, LV_ANIM_OFF);
            return true;
        }
        return false;
    }

private:
    lv_obj_t *list_ = nullptr;
};

}  // namespace

std::unique_ptr<Screen> make_drill_screen(DrillMode mode, Pool pool) {
    auto s = std::make_unique<DrillScreen>(mode, pool);
    return s;
}
std::unique_ptr<Screen> make_copy_screen(Pool pool) { return std::make_unique<CopyScreen>(pool); }
std::unique_ptr<Screen> make_lesson_picker() { return std::make_unique<LessonPicker>(); }
std::unique_ptr<Screen> make_progress_screen() { return std::make_unique<ProgressScreen>(); }

}  // namespace ui
