// SPDX-License-Identifier: GPL-3.0-or-later
// The app shell: status bar, content area, hint bar, and a stack of
// screens. Every screen draws only into the content area.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "core/audio_engine.h"
#include "core/settings.h"
#include "lvgl.h"
#include "platform/platform.h"

namespace ui {

class App;

class Screen {
public:
    virtual ~Screen() = default;
    // Name shown at the left of the status bar.
    virtual std::string title() const = 0;
    // Build widgets into `content` (320 x 136). Called when the screen is
    // shown, including when returning to it.
    virtual void build(lv_obj_t *content) = 0;
    // Handle a key. Return false to let the app handle it (Esc = back).
    virtual bool on_key(const platform::KeyEvent &) { return false; }
    // Called every UI loop iteration (~200 Hz).
    virtual void tick() {}
    // True if the screen takes typed text, so F, Z, X and C are letters and
    // not arrow keys.
    virtual bool wants_text() const { return false; }
    // True if keyboard keying (Settings::keyboard_keying) is live here.
    virtual bool keyboard_keying() const { return false; }
    // Keys shown in the hint bar.
    virtual std::string hints() const { return "Esc back"; }

    App *app = nullptr;
};

class App {
public:
    App(morse::AudioEngine &engine, morse::Settings &settings, std::string settings_path);

    // Create the shell widgets on the active LVGL screen.
    void init();

    void push(std::unique_ptr<Screen> s);
    void pop();
    Screen *top() { return stack_.empty() ? nullptr : stack_.back().get(); }

    void handle_key(const platform::KeyEvent &ev);
    void tick();

    // Push settings changes to the engine, refresh the status bar, and
    // save to disk (debounced).
    void settings_changed();
    void refresh_status();
    void refresh_hints();

    morse::AudioEngine &engine() { return engine_; }
    morse::Settings &settings() { return settings_; }

    void set_audio_name(const std::string &n) { audio_name_ = n; }
    void set_paddle_status(const std::string &s) { paddle_status_ = s; }
    void set_key_source(platform::KeySource *k) { keys_ = k; }
    const std::string &paddle_status() const { return paddle_status_; }
    const std::string &audio_name() const { return audio_name_; }
    std::string key_status() const { return keys_ ? keys_->describe() : "none"; }
    const std::string &settings_path() const { return settings_path_; }

    // Monotonic milliseconds (UI clock).
    static uint32_t millis();

    bool quit_requested() const { return quit_; }

private:
    void show_top();
    void update_keying();
    int battery_percent();

    morse::AudioEngine &engine_;
    morse::Settings &settings_;
    std::string settings_path_;
    std::vector<std::unique_ptr<Screen>> stack_;

    lv_obj_t *status_left_ = nullptr;
    lv_obj_t *status_right_ = nullptr;
    lv_obj_t *content_ = nullptr;
    lv_obj_t *hint_ = nullptr;

    platform::KeySource *keys_ = nullptr;
    std::string audio_name_ = "Speaker";
    std::string paddle_status_;
    uint32_t save_due_ms_ = 0;
    uint32_t battery_next_ms_ = 0;
    int battery_ = -1;
    bool quit_ = false;
};

// Screens (screens.cpp)
std::unique_ptr<Screen> make_home_screen();
std::unique_ptr<Screen> make_settings_screen();
std::unique_ptr<Screen> make_free_keying_screen();
std::unique_ptr<Screen> make_menu_screen(const std::string &which);
std::unique_ptr<Screen> make_about_screen();
// Adds text to a free keying screen (used for screenshots).
void free_keying_append(Screen *s, const std::string &text);

}  // namespace ui
