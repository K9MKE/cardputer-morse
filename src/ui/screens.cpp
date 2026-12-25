// SPDX-License-Identifier: GPL-3.0-or-later
// Home, menus, settings and free keying.
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "core/koch.h"
#include "core/log.h"
#include "core/morse_table.h"
#include "ui/app.h"
#include "ui/theme.h"

namespace ui {

using platform::KeyEvent;

namespace {

// ------------------------------------------------------------ placeholder
// Shown for modes that are designed but not built yet.
class PlaceholderScreen : public Screen {
public:
    PlaceholderScreen(std::string name, std::string what) : name_(std::move(name)), what_(std::move(what)) {}
    std::string title() const override { return name_; }
    void build(lv_obj_t *c) override {
        lv_obj_t *t = label(c, name_.c_str(), font::large(), color::text());
        lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 24);
        lv_obj_t *d = label(c, what_.c_str(), font::body(), color::muted());
        lv_label_set_long_mode(d, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(d, 280);
        lv_obj_set_style_text_align(d, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_align(d, LV_ALIGN_TOP_MID, 0, 60);
    }

private:
    std::string name_, what_;
};

// ------------------------------------------------------------ list menu
struct MenuItem {
    std::string name;
    std::string note;  // right-aligned, muted ("v2")
    std::function<std::unique_ptr<Screen>()> open = nullptr;
};

class MenuScreen : public Screen {
public:
    MenuScreen(std::string name, std::vector<MenuItem> items) : name_(std::move(name)), items_(std::move(items)) {}
    std::string title() const override { return name_; }
    std::string hints() const override { return "Up/Down move  Enter open  Esc back"; }

    void build(lv_obj_t *c) override {
        list_ = box(c, 0, 0, kScreenW, kContentH);
        lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(list_, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_style_pad_all(list_, 4, 0);
        lv_obj_set_style_pad_row(list_, 3, 0);
        lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
        rows_.clear();
        for (const auto &it : items_) {
            lv_obj_t *row = lv_obj_create(list_);
            lv_obj_remove_style_all(row);
            lv_obj_set_size(row, kScreenW - 8, 28);
            lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_t *n = label(row, it.name.c_str(), font::body(), color::text());
            lv_obj_align(n, LV_ALIGN_LEFT_MID, 10, 0);
            if (!it.note.empty()) {
                lv_obj_t *m = label(row, it.note.c_str(), font::small(), color::muted());
                lv_obj_align(m, LV_ALIGN_RIGHT_MID, -10, 0);
            }
            rows_.push_back(row);
        }
        select(sel_);
    }

    bool on_key(const KeyEvent &ev) override {
        switch (ev.key) {
            case platform::K_UP: select(sel_ - 1); return true;
            case platform::K_DOWN: select(sel_ + 1); return true;
            case platform::K_ENTER:
                if (!items_.empty() && items_[sel_].open) app->push(items_[sel_].open());
                return true;
            default: break;
        }
        // Number keys jump straight to an item.
        if (ev.key >= '1' && ev.key <= '9') {
            int i = ev.key - '1';
            if (i < static_cast<int>(items_.size())) {
                select(i);
                if (items_[i].open) app->push(items_[i].open());
            }
            return true;
        }
        return false;
    }

protected:
    void select(int i) {
        if (items_.empty()) return;
        const int n = static_cast<int>(items_.size());
        sel_ = (i % n + n) % n;  // wraps around at both ends
        for (size_t k = 0; k < rows_.size(); ++k) set_focused(rows_[k], static_cast<int>(k) == sel_);
        lv_obj_scroll_to_view(rows_[sel_], LV_ANIM_OFF);
    }

    std::string name_;
    std::vector<MenuItem> items_;
    std::vector<lv_obj_t *> rows_;
    lv_obj_t *list_ = nullptr;
    int sel_ = 0;
};

std::function<std::unique_ptr<Screen>()> soon(const std::string &name, const std::string &what) {
    return [name, what] { return std::make_unique<PlaceholderScreen>(name, what); };
}

// ------------------------------------------------------------ home
struct Tile {
    const char *name;
    const char *sub;
    const char *menu;
};

const Tile kTiles[] = {
    {"Learn", "Koch course", "learn"},
    {"Practice", "Copy drills", "practice"},
    {"Listen", "Screen-free", "listen"},
    {"Send", "Keyer, practice", "send"},
    {"Decode", "Mic or jack", "decode"},
    {"Settings", "Speed, tone", "settings"},
};

class HomeScreen : public Screen {
public:
    std::string title() const override { return "Cardputer Morse"; }
    std::string hints() const override { return "Arrows move  Enter open  Fn+1-4 speed"; }

    void build(lv_obj_t *c) override {
        tiles_.clear();
        const int w = 100, h = 63, gap = 6, x0 = 4, y0 = 4;
        for (int i = 0; i < 6; ++i) {
            const int col = i % 3, row = i / 3;
            lv_obj_t *t = box(c, x0 + col * (w + gap), y0 + row * (h + gap), w, h);
            lv_obj_t *n = label(t, kTiles[i].name, font::title(), color::text());
            lv_obj_align(n, LV_ALIGN_TOP_LEFT, 8, 10);
            lv_obj_t *s = label(t, kTiles[i].sub, font::small(), color::muted());
            lv_obj_align(s, LV_ALIGN_TOP_LEFT, 8, 36);
            lv_obj_t *num = label(t, std::to_string(i + 1).c_str(), font::small(), color::muted());
            lv_obj_align(num, LV_ALIGN_TOP_RIGHT, -8, 10);
            tiles_.push_back(t);
        }
        select(sel_);
    }

    bool on_key(const KeyEvent &ev) override {
        switch (ev.key) {
            case platform::K_LEFT: select(sel_ - 1); return true;
            case platform::K_RIGHT: select(sel_ + 1); return true;
            case platform::K_UP: select(sel_ - 3); return true;
            case platform::K_DOWN: select(sel_ + 3); return true;
            case platform::K_ENTER: open(sel_); return true;
            case platform::K_ESC: return true;  // nothing above home
            default: break;
        }
        if (ev.key >= '1' && ev.key <= '6') {
            select(ev.key - '1');
            open(sel_);
            return true;
        }
        return false;
    }

private:
    void select(int i) {
        sel_ = std::clamp(i, 0, 5);
        for (int k = 0; k < 6; ++k) set_focused(tiles_[k], k == sel_);
    }
    void open(int i) {
        if (std::string(kTiles[i].menu) == "settings") {
            app->push(make_settings_screen());
        } else {
            app->push(make_menu_screen(kTiles[i].menu));
        }
    }

    std::vector<lv_obj_t *> tiles_;
    int sel_ = 0;
};

// ------------------------------------------------------------ settings
struct Setting {
    std::string name;
    std::function<std::string(const morse::Settings &)> show;
    std::function<void(morse::Settings &, int dir)> change;
    // Rows that open another screen (Enter or Right) instead of changing.
    std::function<std::unique_ptr<Screen>()> open = nullptr;
    std::string group = "";  // sub-menu it lives in; empty = top level
};


std::vector<Setting> all_settings() {
    using morse::Settings;
    auto num = [](const char *name, int Settings::*field, int step, const char *unit) {
        return Setting{name,
                       [field, unit](const Settings &s) { return std::to_string(s.*field) + unit; },
                       [field, step](Settings &s, int d) { s.*field += d * step; }};
    };
    auto flag = [](const char *name, bool Settings::*field) {
        return Setting{name, [field](const Settings &s) { return std::string(s.*field ? "On" : "Off"); },
                       [field](Settings &s, int) { s.*field = !(s.*field); }};
    };
    std::vector<Setting> v;
    v.push_back(num("Character speed", &Settings::char_wpm, 1, " WPM"));
    v.push_back(num("Effective speed", &Settings::effective_wpm, 1, " WPM"));
    v.push_back({"Spacing style", [](const Settings &s) { return std::string(morse::to_string(s.spacing)); },
                 [](Settings &s, int) {
                     s.spacing = s.spacing == morse::SpacingStyle::Farnsworth ? morse::SpacingStyle::Wordsworth
                                                                              : morse::SpacingStyle::Farnsworth;
                 }});
    v.push_back(num("Extra character gap", &Settings::extra_char_gap_ms, 20, " ms"));
    v.push_back(num("Extra word gap", &Settings::extra_word_gap_ms, 50, " ms"));
    v.push_back({"Weight (dah:dit)",
                 [](const Settings &s) {
                     char b[16];
                     snprintf(b, sizeof(b), "%.1f : 1", s.weight_tenths / 10.0);
                     return std::string(b);
                 },
                 [](Settings &s, int d) { s.weight_tenths += d; }});
    v.push_back(num("Tone", &Settings::tone_hz, 10, " Hz"));
    v.push_back(num("Rise and fall", &Settings::rise_ms, 1, " ms"));
    v.push_back(num("Volume", &Settings::volume, 5, "%"));
    v.push_back(flag("Sidetone while keying", &Settings::sidetone));
    v.push_back({"Audio buffer",
                 [](const Settings &s) {
                     return s.audio_buffer_ms ? std::to_string(s.audio_buffer_ms) + " ms" : std::string("Auto");
                 },
                 [](Settings &s, int d) {
                     // Auto, then 10 to 160 ms. Raise it if the tone sounds raspy.
                     static const int steps[] = {0, 10, 20, 40, 80, 160};
                     int i = 0;
                     while (i < 5 && steps[i] != s.audio_buffer_ms) ++i;
                     s.audio_buffer_ms = steps[std::clamp(i + d, 0, 5)];
                 }});
    v.push_back({"Keyer mode", [](const Settings &s) { return std::string(morse::to_string(s.keyer)); },
                 [](Settings &s, int d) {
                     int m = (static_cast<int>(s.keyer) + d + 4) % 4;
                     s.keyer = static_cast<morse::KeyerMode>(m);
                 }});
    v.push_back(flag("Swap paddles", &Settings::swap_paddles));
    v.push_back(flag("Paddle memory", &Settings::paddle_memory));
    v.push_back({"Key input", [](const Settings &s) { return std::string(morse::key_input_name(s.key_input)); },
                 [](Settings &s, int) { s.key_input = 1 - s.key_input; }});
    v.push_back({"Keyboard keying",
                 [](const Settings &s) { return std::string(morse::keyboard_keying_name(s.keyboard_keying)); },
                 [](Settings &s, int d) { s.keyboard_keying = (s.keyboard_keying + d + 4) % 4; }});
    v.push_back({"Answer timeout",
                 [](const Settings &s) {
                     return s.answer_timeout_s ? std::to_string(s.answer_timeout_s) + " s" : std::string("Off");
                 },
                 [](Settings &s, int d) { s.answer_timeout_s += d; }});
    v.push_back(num("Repeat on miss", &Settings::repeat_on_miss, 1, "x"));
    v.push_back(num("Koch pass mark", &Settings::koch_pass_percent, 5, "%"));
    v.push_back(flag("Show character", &Settings::show_character));
    v.push_back(num("New char: plays", &Settings::intro_repeats, 1, "x"));
    v.push_back({"New char: pause",
                 [](const Settings &s) {
                     char b[16];
                     snprintf(b, sizeof(b), "%.1f s", s.intro_pause_tenths / 10.0);
                     return std::string(b);
                 },
                 [](Settings &s, int d) { s.intro_pause_tenths += d * 5; }});
    v.push_back(flag("Focus review", &Settings::focus_review));
    v.push_back(flag("Debug logging", &Settings::debug_logging));
    v.push_back({"Speak answers", [](const Settings &s) { return std::string(morse::to_string(s.speech)); },
                 [](Settings &s, int d) {
                     int m = (static_cast<int>(s.speech) + d + 3) % 3;
                     s.speech = static_cast<morse::SpeechStyle>(m);
                 }});
    v.push_back({"Bluetooth audio", [](const Settings &) { return std::string(">"); }, nullptr,
                 [] { return make_bluetooth_screen(); }});
    v.push_back({"My station",
                 [](const Settings &s) { return s.my_call.empty() ? std::string("set >") : s.my_call + " >"; },
                 nullptr, [] { return make_station_screen(); }});
    v.push_back({"Exchanges",
                 [](const Settings &s) {
                     int n = 0;
                     for (int i = 0; i < 16; ++i) n += (s.exchanges >> i) & 1;
                     return std::to_string(n) + " on >";
                 },
                 nullptr, [] { return make_exchange_types_screen(); }});
    v.push_back({"About and log", [](const Settings &) { return std::string(">"); }, nullptr,
                 [] { return make_about_screen(); }});
    // Sort rows into sub-menus.
    const std::vector<std::pair<std::string, std::vector<std::string>>> groups = {
        {"Speed and spacing",
         {"Character speed", "Effective speed", "Spacing style", "Extra character gap", "Extra word gap",
          "Weight (dah:dit)"}},
        {"Sound", {"Tone", "Rise and fall", "Volume", "Sidetone while keying", "Audio buffer", "Speak answers"}},
        {"Keyer and keys", {"Keyer mode", "Swap paddles", "Paddle memory", "Key input", "Keyboard keying"}},
        {"Training",
         {"Answer timeout", "Repeat on miss", "Koch pass mark", "Show character", "New char: plays",
          "New char: pause", "Focus review"}},
    };
    for (auto &st : v) {
        for (const auto &[g, names] : groups) {
            if (std::find(names.begin(), names.end(), st.name) != names.end()) st.group = g;
        }
    }
    return v;
}

class SettingsScreen : public Screen {
public:
    explicit SettingsScreen(std::string group = "") : group_(std::move(group)) {
        std::vector<std::string> groups;
        for (auto &st : all_settings()) {
            if (st.group == group_) {
                items_.push_back(st);
            } else if (group_.empty() &&
                       std::find(groups.begin(), groups.end(), st.group) == groups.end()) {
                // A row that opens the sub-menu, in order of first use.
                groups.push_back(st.group);
                const std::string g = st.group;
                items_.push_back({g, [](const morse::Settings &) { return std::string(">"); }, nullptr,
                                  [g] { return make_settings_group(g); }});
            }
        }
        // Sub-menus first, then the rows that open their own screens.
        std::stable_partition(items_.begin(), items_.end(), [&](const Setting &x) {
            return std::find(groups.begin(), groups.end(), x.name) != groups.end();
        });
    }
    std::string title() const override { return group_.empty() ? "Settings" : group_; }
    std::string hints() const override {
        return group_.empty() ? "Up/Down pick  Enter open  Left/Right set  Esc" : "Up/Down pick  Left/Right set  Enter test  Esc";
    }

    void build(lv_obj_t *c) override {
        list_ = box(c, 0, 0, kScreenW, kContentH);
        lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(list_, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_style_pad_all(list_, 4, 0);
        lv_obj_set_style_pad_row(list_, 2, 0);
        lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
        rows_.clear();
        values_.clear();
        for (const auto &it : items_) {
            lv_obj_t *row = lv_obj_create(list_);
            lv_obj_remove_style_all(row);
            lv_obj_set_size(row, kScreenW - 8, 24);
            lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_t *n = label(row, it.name.c_str(), font::body(), color::text());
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
                if (items_[sel_].open) {
                    if (ev.key == platform::K_RIGHT) app->push(items_[sel_].open());
                    return true;
                }
                items_[sel_].change(app->settings(), ev.key == platform::K_RIGHT ? 1 : -1);
                app->settings_changed();
                refresh();
                return true;
            case platform::K_ENTER:
                if (items_[sel_].open) {
                    app->push(items_[sel_].open());
                    return true;
                }
                // Play a sample so changes can be heard right away.
                app->engine().stop_playback();
                app->engine().play_text("PARIS PARIS");
                return true;
            default: return false;
        }
    }

    void tick() override {
        // Fn speed shortcuts may change values behind our back.
        if (app->settings().char_wpm != shown_wpm_ || app->settings().effective_wpm != shown_eff_) refresh();
    }

private:
    void refresh() {
        for (size_t i = 0; i < items_.size(); ++i) {
            lv_label_set_text(values_[i], items_[i].show(app->settings()).c_str());
        }
        shown_wpm_ = app->settings().char_wpm;
        shown_eff_ = app->settings().effective_wpm;
    }
    void select(int i) {
        const int n = static_cast<int>(items_.size());
        sel_ = (i % n + n) % n;  // wraps around at both ends
        for (size_t k = 0; k < rows_.size(); ++k) set_focused(rows_[k], static_cast<int>(k) == sel_);
        lv_obj_scroll_to_view(rows_[sel_], LV_ANIM_OFF);
    }

    std::string group_;
    std::vector<Setting> items_;
    std::vector<lv_obj_t *> rows_, values_;
    lv_obj_t *list_ = nullptr;
    int sel_ = 0;
    int shown_wpm_ = 0, shown_eff_ = 0;
};

// ------------------------------------------------------------ free keying
// Key with the paddle and see it decoded, or type on the keyboard to hear
// it sent. Good for checking wiring, speed and keyer mode.
class FreeKeyingScreen : public Screen {
public:
    std::string title() const override { return "Send: free keying"; }
    bool wants_text() const override { return true; }
    bool keyboard_keying() const override { return true; }
    std::string hints() const override {
        switch (app->settings().keyboard_keying) {
            case 1: return "Q dit  P dah  Type to play  Tab clear  Esc";
            case 2: return "A dit  L dah  Type to play  Tab clear  Esc";
            case 3: return "Space key  Type to play  Tab clear  Esc";
            default: return "Paddle to key  Type to play  Tab clear  Esc";
        }
    }

    void build(lv_obj_t *c) override {
        info_ = label(c, "", font::small(), color::muted());
        lv_obj_align(info_, LV_ALIGN_TOP_LEFT, 8, 4);
        text_ = label(c, "", font::large(), color::text());
        lv_label_set_long_mode(text_, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(text_, kScreenW - 16);
        lv_obj_align(text_, LV_ALIGN_TOP_LEFT, 8, 22);
        pattern_ = label(c, "", font::xlarge(), color::accent());
        lv_obj_align(pattern_, LV_ALIGN_BOTTOM_MID, 0, -4);
        app->engine().reset_decoder(false);
        update_info();
        lv_label_set_text(text_, shown().c_str());
    }

    bool on_key(const KeyEvent &ev) override {
        if (ev.key == platform::K_TAB) {
            decoded_.clear();
            lv_label_set_text(text_, "");
            return true;
        }
        if ((ev.key == ' ' && app->settings().keyboard_keying != 3) || (ev.key > 32 && ev.key < 127 && morse::pattern_for(std::string(1, static_cast<char>(ev.key))))) {
            app->engine().play_text(std::string(1, static_cast<char>(ev.key)));
            return true;
        }
        return false;
    }

    void tick() override {
        std::string d = app->engine().take_decoded();
        if (!d.empty()) {
            decoded_ += d;
            lv_label_set_text(text_, shown().c_str());
            update_info();
        }
        std::string p = app->engine().current_pattern();
        if (p != last_pattern_) {
            last_pattern_ = p;
            lv_label_set_text(pattern_, p.c_str());
        }
    }

    // For screenshots and demos.
    void append(const std::string &s) {
        decoded_ += s;
        if (text_) lv_label_set_text(text_, shown().c_str());
    }

private:
    std::string shown() const {
        // Last ~3 lines' worth.
        return decoded_.size() > 66 ? decoded_.substr(decoded_.size() - 66) : decoded_;
    }
    void update_info() {
        char b[128];
        snprintf(b, sizeof(b), "%s   you: %.0f WPM   %s", morse::to_string(app->settings().keyer),
                 app->engine().keyed_wpm(), app->paddle_status().c_str());
        lv_label_set_text(info_, b);
    }

    lv_obj_t *info_ = nullptr, *text_ = nullptr, *pattern_ = nullptr;
    std::string decoded_, last_pattern_;
};

// ------------------------------------------------------------ about
#ifndef CM_VERSION
#define CM_VERSION "dev"
#endif
#ifndef CM_GIT_REV
#define CM_GIT_REV "unknown"
#endif
#ifndef CM_BUILD_DATE
#define CM_BUILD_DATE ""
#endif

class AboutScreen : public Screen {
public:
    std::string title() const override { return "About"; }
    std::string hints() const override { return "Up/Down scroll  Enter refresh  Esc back"; }

    void build(lv_obj_t *c) override {
        list_ = box(c, 0, 0, kScreenW, kContentH);
        lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(list_, LV_SCROLLBAR_MODE_AUTO);
        lv_obj_set_style_pad_all(list_, 6, 0);
        lv_obj_set_style_pad_row(list_, 1, 0);
        lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
        fill();
    }

    bool on_key(const KeyEvent &ev) override {
        switch (ev.key) {
            case platform::K_UP: lv_obj_scroll_by_bounded(list_, 0, 40, LV_ANIM_OFF); return true;
            case platform::K_DOWN: lv_obj_scroll_by_bounded(list_, 0, -40, LV_ANIM_OFF); return true;
            case platform::K_ENTER:
                lv_obj_clean(list_);
                fill();
                return true;
            default: return false;
        }
    }

private:
    void line(const std::string &text, const lv_font_t *f, lv_color_t col) {
        lv_obj_t *l = label(list_, text.c_str(), f, col);
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(l, kScreenW - 16);
    }

    void fill() {
        line(std::string("Cardputer Morse ") + CM_VERSION, font::title(), color::accent());
        line(std::string("Revision ") + CM_GIT_REV + "   built " + CM_BUILD_DATE, font::small(), color::text());
        line("GPL-3.0  github.com/K9MKE/cardputer-morse", font::small(), color::muted());
        line("Audio: " + app->audio_name(), font::small(), color::text());
        const std::string problem = app->audio_problem();
        if (!problem.empty()) line(problem, font::small(), color::accent());
        line("Paddle: " + app->paddle_status(), font::small(), color::text());
        line("Decoder input: " + std::string(app->audio_in() ? app->audio_in()->describe() : "none"), font::small(),
             color::text());
        line("Keyboard: " + app->key_status(), font::small(), color::text());
        line("Settings: " + app->settings_path(), font::small(), color::muted());
        line("Log: " + (morse::log::path().empty() ? std::string("not open") : morse::log::path()), font::small(),
             color::muted());
        line("Recent log", font::body(), color::accent());
        auto recent = morse::log::recent(40);
        for (auto it = recent.rbegin(); it != recent.rend(); ++it) line(*it, font::small(), color::muted());
    }

    lv_obj_t *list_ = nullptr;
};

}  // namespace

std::unique_ptr<Screen> make_about_screen() { return std::make_unique<AboutScreen>(); }

std::unique_ptr<Screen> make_home_screen() { return std::make_unique<HomeScreen>(); }
std::unique_ptr<Screen> make_settings_screen() { return std::make_unique<SettingsScreen>(); }
std::unique_ptr<Screen> make_settings_group(const std::string &group) { return std::make_unique<SettingsScreen>(group); }
std::unique_ptr<Screen> make_free_keying_screen() { return std::make_unique<FreeKeyingScreen>(); }

void free_keying_append(Screen *s, const std::string &text) {
    if (auto *f = dynamic_cast<FreeKeyingScreen *>(s)) f->append(text);
}

namespace {

// Drills for the characters in app->focus(). With `from_progress`, works
// them out from long-term progress first.
class FocusMenuScreen : public MenuScreen {
public:
    explicit FocusMenuScreen(bool from_progress) : MenuScreen("Focus", {}), from_progress_(from_progress) {}

    std::string title() const override { return "Focus: " + names_; }

    void build(lv_obj_t *c) override {
        if (from_progress_ && !computed_) {
            computed_ = true;
            auto pool = app->koch_pool();
            auto weak = morse::weak_symbols(app->progress(), pool);
            if (weak.empty()) {
                // Nothing weak in the lesson yet; look at everything tried.
                std::vector<std::string> all;
                for (const auto &[sym, st] : app->progress().all()) all.push_back(sym);
                weak = morse::weak_symbols(app->progress(), all);
            }
            if (weak.empty()) {
                lv_obj_t *t = label(c, "No weak letters yet", font::large(), color::text());
                lv_obj_align(t, LV_ALIGN_TOP_MID, 0, 24);
                lv_obj_t *d = label(c,
                                    "Letters you miss or are slow on show up here after a few drills. "
                                    "Try Hear and press.",
                                    font::body(), color::muted());
                lv_label_set_long_mode(d, LV_LABEL_LONG_WRAP);
                lv_obj_set_width(d, 280);
                lv_obj_set_style_text_align(d, LV_TEXT_ALIGN_CENTER, 0);
                lv_obj_align(d, LV_ALIGN_TOP_MID, 0, 60);
                return;
            }
            app->set_focus(morse::focus_pool(weak, pool, app->progress()));
        }
        names_.clear();
        for (const auto &s : app->focus()) names_ += (names_.empty() ? "" : " ") + s;
        auto drill = [](DrillMode m) { return [m] { return make_drill_screen(m, Pool::Focus); }; };
        items_ = {
            {"Hear and press", "keyboard", drill(DrillMode::HearPress)},
            {"Copy groups", "type", [] { return make_copy_screen(Pool::Focus); }},
            {"Hear and key", "paddle", drill(DrillMode::HearKey)},
            {"Send practice", "paddle", drill(DrillMode::Send)},
        };
        MenuScreen::build(c);
        app->refresh_status();
    }

private:
    bool from_progress_;
    bool computed_ = false;
    std::string names_;
};

}  // namespace

std::unique_ptr<Screen> make_focus_menu() { return std::make_unique<FocusMenuScreen>(false); }
std::unique_ptr<Screen> make_focus_from_progress() { return std::make_unique<FocusMenuScreen>(true); }

// Learn: the first row names the lesson to start or carry on with.
class LearnMenuScreen : public MenuScreen {
public:
    using MenuScreen::MenuScreen;
    void build(lv_obj_t *c) override {
        const int lesson = app->settings().koch_lesson;
        const auto &order = morse::koch_lcwo().chars;
        items_[0].name = "Start lesson " + std::to_string(lesson);
        items_[0].note = lesson >= 1 && lesson <= static_cast<int>(order.size())
                             ? "new: " + order[static_cast<size_t>(lesson - 1)]
                             : "";
        MenuScreen::build(c);
    }
};

std::unique_ptr<Screen> make_menu_screen(const std::string &which) {
    std::vector<MenuItem> items;
    std::string name;
    auto drill = [](DrillMode m, Pool p) { return [m, p] { return make_drill_screen(m, p); }; };
    if (which == "learn") {
        name = "Learn";
        items = {
            {"Start lesson", "", drill(DrillMode::NewChar, Pool::Koch)},
            {"Lesson picker", "", [] { return make_lesson_picker(); }},
            {"Hear and press", "keyboard", drill(DrillMode::HearPress, Pool::Koch)},
            {"Hear and key", "paddle", drill(DrillMode::HearKey, Pool::Koch)},
            {"Copy groups", "lesson letters", [] { return make_copy_screen(Pool::Koch); }},
            {"Focus on weak letters", "", [] { return make_focus_from_progress(); }},
            {"Progress", "", [] { return make_progress_screen(); }},
        };
    } else if (which == "practice") {
        name = "Practice";
        items = {
            {"Copy practice", "lesson letters", [] { return make_copy_screen(Pool::Koch); }},
            {"Head copy: common words", "", drill(DrillMode::HeadCopy, Pool::Common)},
            {"Head copy: ham words", "", drill(DrillMode::HeadCopy, Pool::Ham)},
            {"Hear and say", "lesson", drill(DrillMode::HearSay, Pool::Koch)},
            {"Hear and press: all", "A-Z 0-9", drill(DrillMode::HearPress, Pool::Letters)},
            {"POTA: copy the activator", "", [] { return make_exchange_screen(false, "pota"); }},
            {"Contest copy", "Settings > Exchanges", [] { return make_exchange_screen(false, ""); }},
            {"Callsign sprint", "speed climbs", [] { return make_sprint_screen(); }},
            {"Your lists: head copy", "~/morse-lists", [] { return make_custom_lists_screen("practice"); }},
        };
    } else if (which == "listen") {
        name = "Listen";
        items = {
            {"Morse + voice: lesson", "", drill(DrillMode::MorseVoice, Pool::Koch)},
            {"Morse + voice: A-Z 0-9", "", drill(DrillMode::MorseVoice, Pool::Letters)},
            {"Morse + voice: words", "", drill(DrillMode::MorseVoice, Pool::Common)},
            {"Morse + voice: ham", "", drill(DrillMode::MorseVoice, Pool::Ham)},
            {"Hear and say: A-Z 0-9", "", drill(DrillMode::HearSay, Pool::Letters)},
            {"POTA QSOs: read along", "real parks", [] { return make_pota_listen_screen(); }},
            {"POTA: copy the activator", "type it", [] { return make_exchange_screen(false, "pota"); }},
            {"Contest copy", "type it", [] { return make_exchange_screen(false, ""); }},
            {"News in Morse", "W1AW, RSS", [] { return make_news_screen(); }},
            {"Books in Morse", "Gutenberg", [] { return make_books_screen(); }},
            {"Your lists", "~/morse-lists", [] { return make_custom_lists_screen("listen"); }},
        };
    } else if (which == "send") {
        name = "Send";
        items = {
            {"Free keying", "", [] { return make_free_keying_screen(); }},
            {"Send practice: lesson", "", drill(DrillMode::Send, Pool::Koch)},
            {"Send practice: words", "", drill(DrillMode::Send, Pool::Common)},
            {"Send practice: ham", "", drill(DrillMode::Send, Pool::Ham)},
            {"POTA: hunt a park", "your call", [] { return make_exchange_screen(true, "pota"); }},
            {"QSO simulator", "you call CQ", [] { return make_qso_sim_screen(); }},
            {"Contest send", "Settings > Exchanges", [] { return make_exchange_screen(true, ""); }},
            {"Fist analysis", "straight key", [] { return make_fist_screen(); }},
            {"Send practice: your lists", "", [] { return make_custom_lists_screen("send"); }},
        };
    } else if (which == "decode") {
        name = "Decode";
        items = {
            {"Decode now", "mic or jack", [] { return make_decode_screen(); }},
            {"Saved decodes", "", [] { return make_saved_decodes_screen(); }},
            {"Connecting a radio", "", soon("Connecting a radio",
                                            "Hold the Cardputer near the speaker, or feed the radio's audio "
                                            "into the jack's mic contact through a TRRS cable with about "
                                            "20 dB of attenuation. See docs/wiring.md.")},
        };
    }
    if (which == "learn") return std::make_unique<LearnMenuScreen>(name, items);
    return std::make_unique<MenuScreen>(name, items);
}

}  // namespace ui
