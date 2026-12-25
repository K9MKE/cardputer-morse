// SPDX-License-Identifier: GPL-3.0-or-later
// The app shell: status bar, content area, hint bar, and a stack of
// screens. Every screen draws only into the content area.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "core/audio_engine.h"
#include "core/bluetooth.h"
#include "core/clips.h"
#include "core/settings.h"
#include "core/trainer.h"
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

    // ---- Training data ----
    // Load voice clips, word lists and saved progress from `data_dir`.
    void load_data(const std::string &data_dir, const std::string &progress_path);
    morse::ClipLibrary &clips() { return clips_; }
    morse::Progress &progress() { return progress_; }
    void save_progress();
    morse::Picker &picker() { return picker_; }
    const std::vector<std::string> &common_words() const { return common_words_; }
    const std::vector<std::string> &ham_words() const { return ham_words_; }
    const std::string &data_dir() const { return data_dir_; }
    // Characters of the current Koch lesson.
    std::vector<std::string> koch_pool() const;
    // Characters for the current focus lesson (Pool::Focus).
    const std::vector<std::string> &focus() const { return focus_; }
    void set_focus(std::vector<std::string> f) { focus_ = std::move(f); }
    // Items of the custom list in use (Pool::Custom), and its name.
    const std::vector<std::string> &custom() const { return custom_; }
    const std::string &custom_name() const { return custom_name_; }
    void set_custom(std::string name, std::vector<std::string> items) {
        custom_name_ = std::move(name);
        custom_ = std::move(items);
    }

    // Queue the spoken name of a character, or a word. `force` speaks even
    // when Speak answers is Off (for audio-only modes). Returns false if
    // there is nothing to say (speech off or no clip).
    bool speak(const std::string &item, bool force = false);
    // While on, speak() prefers word clips for single letters (ham lists).
    void set_prefer_words(bool on) { prefer_words_ = on; }

    void set_audio_name(const std::string &n) { audio_name_ = n; }
    void set_paddle_status(const std::string &s) { paddle_status_ = s; }
    void set_key_source(platform::KeySource *k) { keys_ = k; }
    void set_audio_in(platform::AudioIn *a) { audio_in_ = a; }
    void set_audio_out(platform::AudioOut *a) { audio_out_ = a; }
    // Send sound to connected Bluetooth headphones at `addr` along `route`
    // (from parse_bt_connect: BlueALSA, or a PulseAudio/PipeWire sink), or
    // back to the speaker with an empty addr. Returns false and keeps the
    // old output if the Bluetooth audio will not open.
    bool route_audio(const std::string &addr, const morse::BtConnectResult &route = {});
    // Reconnect saved headphones at start-up (in the background).
    void reconnect_bluetooth();
    platform::AudioIn *audio_in() { return audio_in_; }
    const std::string &paddle_status() const { return paddle_status_; }
    const std::string &audio_name() const { return audio_name_; }
    // Why there is no sound; empty if there is.
    std::string audio_problem() const { return audio_out_ ? audio_out_->problem() : ""; }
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
    platform::AudioIn *audio_in_ = nullptr;
    platform::AudioOut *audio_out_ = nullptr;
    morse::AsyncCommand bt_job_, bt_watch_;
    uint32_t bt_watch_ms_ = 0;
    morse::ClipLibrary clips_;
    morse::Progress progress_;
    std::string progress_path_;
    std::string data_dir_;
    morse::Picker picker_;
    std::vector<std::string> common_words_, ham_words_, focus_, custom_;
    std::string custom_name_;
    std::string audio_name_ = "Speaker";
    std::string paddle_status_;
    uint32_t save_due_ms_ = 0;
    uint32_t battery_next_ms_ = 0;
    uint32_t vol_shown_until_ = 0;
    // No sound: keep trying to open the speaker, and say why if it lasts.
    void watch_audio(uint32_t now);
    void show_audio_notice(const std::string &why);
    void hide_audio_notice();
    lv_obj_t *audio_box_ = nullptr;
    uint32_t audio_retry_ms_ = 0, audio_lost_ms_ = 0, audio_box_until_ = 0;
    bool audio_lost_ = false, audio_told_ = false;
    // "Hold Esc to leave" pop-up.
    void update_esc_hold();
    lv_obj_t *esc_box_ = nullptr, *esc_bar_ = nullptr, *esc_lbl_ = nullptr;
    int battery_ = -1;
    bool quit_ = false;
    bool fn_shown_ = false;
    bool prefer_words_ = false;
    uint32_t layout_check_ms_ = 0;  // a tapped Fn is waiting (shown in the status bar)
};

// Screens (screens.cpp)
std::unique_ptr<Screen> make_home_screen();
std::unique_ptr<Screen> make_settings_screen();
std::unique_ptr<Screen> make_settings_group(const std::string &group);
std::unique_ptr<Screen> make_free_keying_screen();
std::unique_ptr<Screen> make_menu_screen(const std::string &which);
std::unique_ptr<Screen> make_about_screen();

// Training screens (training.cpp)
enum class DrillMode { HearPress, HearKey, HearSay, MorseVoice, NewChar, HeadCopy, Send };
enum class Pool { Koch, Letters, Common, Ham, Focus, Custom };
std::unique_ptr<Screen> make_drill_screen(DrillMode mode, Pool pool);
std::unique_ptr<Screen> make_copy_screen(Pool pool = Pool::Koch);
// Menu of focus drills for app->focus().
std::unique_ptr<Screen> make_focus_menu();
// Work out the weak characters from progress and open the focus menu.
std::unique_ptr<Screen> make_focus_from_progress();
std::unique_ptr<Screen> make_lesson_picker();
std::unique_ptr<Screen> make_progress_screen();
// Decoding (decode.cpp)
std::unique_ptr<Screen> make_decode_screen();
std::unique_ptr<Screen> make_saved_decodes_screen();

// News and books in Morse (reading.cpp)
std::unique_ptr<Screen> make_news_screen();
std::unique_ptr<Screen> make_books_screen();
std::unique_ptr<Screen> make_book_search_screen();

// On-air exchanges (exchange.cpp). `type` is an exchange id such as
// "pota", or empty for a random type from Settings > Exchanges.
std::unique_ptr<Screen> make_exchange_screen(bool send, const std::string &type);
std::unique_ptr<Screen> make_exchange_types_screen();
// Example POTA contacts to listen to and read along with.
std::unique_ptr<Screen> make_pota_listen_screen();
std::unique_ptr<Screen> make_station_screen();
// More practice (practice_extra.cpp)
std::unique_ptr<Screen> make_fist_screen();
// demo: a sample contact with no sound, for screenshots.
std::unique_ptr<Screen> make_qso_sim_screen(bool demo = false);
std::unique_ptr<Screen> make_sprint_screen();
// Your own lists; `use` is "listen", "practice" or "send".
std::unique_ptr<Screen> make_custom_lists_screen(const std::string &use);

// Bluetooth headphones (bluetooth.cpp)
std::unique_ptr<Screen> make_bluetooth_screen();

// Log overlapping or cut-off labels on the screen (layout_check.cpp).
void check_layout(const std::string &where);

// Adds text to a free keying screen (used for screenshots).
void free_keying_append(Screen *s, const std::string &text);

}  // namespace ui
