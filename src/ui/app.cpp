// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/app.h"

#include <dirent.h>

#include <cstdio>
#include <ctime>
#include <fstream>

#include "ui/theme.h"

namespace ui {

using platform::KeyEvent;

uint32_t App::millis() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint32_t>(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
}

App::App(morse::AudioEngine &engine, morse::Settings &settings, std::string settings_path)
    : engine_(engine), settings_(settings), settings_path_(std::move(settings_path)) {}

void App::init() {
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, color::bg(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    // Status bar
    lv_obj_t *bar = box(scr, 0, 0, kScreenW, kStatusH);
    lv_obj_set_style_bg_color(bar, color::bar(), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    status_left_ = label(bar, "", font::small(), color::accent());
    lv_obj_align(status_left_, LV_ALIGN_LEFT_MID, 4, 0);
    status_right_ = label(bar, "", font::small(), color::muted());
    lv_obj_align(status_right_, LV_ALIGN_RIGHT_MID, -4, 0);

    // Content
    content_ = box(scr, 0, kStatusH, kScreenW, kContentH);

    // Hint bar
    lv_obj_t *hb = box(scr, 0, kScreenH - kHintH, kScreenW, kHintH);
    lv_obj_set_style_bg_color(hb, color::bar(), 0);
    lv_obj_set_style_bg_opa(hb, LV_OPA_COVER, 0);
    hint_ = label(hb, "", font::small(), color::muted());
    lv_obj_align(hint_, LV_ALIGN_CENTER, 0, 0);

    engine_.apply(settings_);
}

void App::push(std::unique_ptr<Screen> s) {
    s->app = this;
    stack_.push_back(std::move(s));
    show_top();
}

void App::pop() {
    if (stack_.size() <= 1) return;
    stack_.pop_back();
    show_top();
}

void App::show_top() {
    engine_.stop_playback();
    lv_obj_clean(content_);
    if (Screen *s = top()) s->build(content_);
    refresh_status();
    refresh_hints();
}

void App::refresh_hints() {
    if (Screen *s = top()) lv_label_set_text(hint_, s->hints().c_str());
}

int App::battery_percent() {
    // The fuel gauge shows up as a power_supply device with "capacity".
    DIR *d = opendir("/sys/class/power_supply");
    if (!d) return -1;
    int pct = -1;
    while (dirent *e = readdir(d)) {
        if (e->d_name[0] == '.') continue;
        std::ifstream f(std::string("/sys/class/power_supply/") + e->d_name + "/capacity");
        int v;
        if (f >> v) {
            pct = v;
            break;
        }
    }
    closedir(d);
    return pct;
}

void App::refresh_status() {
    Screen *s = top();
    lv_label_set_text(status_left_, s ? s->title().c_str() : "");
    char buf[96];
    char batt[16] = "";
    if (battery_ >= 0) std::snprintf(batt, sizeof(batt), "   %d%%", battery_);
    std::snprintf(buf, sizeof(buf), "%d/%d WPM   %d Hz   %s%s", settings_.char_wpm,
                  std::min(settings_.effective_wpm, settings_.char_wpm), settings_.tone_hz,
                  audio_name_.c_str(), batt);
    lv_label_set_text(status_right_, buf);
}

void App::settings_changed() {
    settings_.sanitize();
    engine_.apply(settings_);
    refresh_status();
    save_due_ms_ = millis() + 1500;
}

void App::handle_key(const KeyEvent &ev) {
    // Speed shortcuts work everywhere.
    if (ev.fn) {
        bool handled = true;
        switch (ev.key) {
            case platform::K_UP: settings_.char_wpm++; break;
            case platform::K_DOWN: settings_.char_wpm--; break;
            case platform::K_RIGHT: settings_.effective_wpm++; break;
            case platform::K_LEFT: settings_.effective_wpm--; break;
            case 'S':
                push(make_settings_screen());
                return;
            case 'V': {
                int v = (static_cast<int>(settings_.speech) + 1) % 3;
                settings_.speech = static_cast<morse::SpeechStyle>(v);
                break;
            }
            default: handled = false;
        }
        if (handled) {
            settings_changed();
            return;
        }
    }
    Screen *s = top();
    if (s && s->on_key(ev)) return;
    if (ev.key == platform::K_ESC) pop();
}

void App::tick() {
    const uint32_t now = millis();
    if (save_due_ms_ && now >= save_due_ms_) {
        save_due_ms_ = 0;
        if (!settings_path_.empty() && !settings_.save(settings_path_)) {
            std::fprintf(stderr, "settings: could not save %s\n", settings_path_.c_str());
        }
    }
    if (now >= battery_next_ms_) {
        battery_next_ms_ = now + 30000;
        int b = battery_percent();
        if (b != battery_) {
            battery_ = b;
            refresh_status();
        }
    }
    if (Screen *s = top()) s->tick();
}

}  // namespace ui
