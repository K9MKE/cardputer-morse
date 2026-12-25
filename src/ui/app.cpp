// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/app.h"

#include <dirent.h>

#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <ctime>
#include <fstream>

#include "core/koch.h"
#include "core/log.h"
#include "core/morse_table.h"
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
    lv_label_set_long_mode(status_left_, LV_LABEL_LONG_DOT);
    lv_obj_set_height(status_left_, 16);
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

void App::load_data(const std::string &data_dir, const std::string &progress_path) {
    data_dir_ = data_dir;
    clips_.set_dir(data_dir + "/voice", engine_.sample_rate());
    common_words_ = morse::load_word_list(data_dir + "/words/common.txt");
    ham_words_ = morse::load_word_list(data_dir + "/words/ham.txt");
    progress_path_ = progress_path;
    if (!progress_path_.empty()) progress_.load(progress_path_);
    morse::log::info("data: %s, %d voice clips, %zu + %zu words, %zu characters of progress", data_dir.c_str(),
                     clips_.count(), common_words_.size(), ham_words_.size(), progress_.all().size());
}

void App::save_progress() {
    if (!progress_path_.empty() && !progress_.save(progress_path_)) {
        morse::log::info("progress: could not save %s", progress_path_.c_str());
    }
}

std::vector<std::string> App::koch_pool() const {
    return morse::koch_chars(morse::koch_lcwo(), settings_.koch_lesson);
}

bool App::speak(const std::string &item, bool force) {
    morse::SpeechStyle style = settings_.speech;
    if (style == morse::SpeechStyle::Off) {
        if (!force) return false;
        style = morse::SpeechStyle::LetterName;
    }
    morse::PcmPtr clip;
    // Ham words that are also letters (K, R) have their own explained clip.
    if (item.size() == 1 && style != morse::SpeechStyle::Phonetic && prefer_words_) clip = clips_.get("word_" + item);
    if (clip) {
    } else if (morse::code_for_symbol(item)) {
        const std::string id = morse::clip_id(item);
        if (style == morse::SpeechStyle::Phonetic) clip = clips_.get("phon_" + id);
        if (!clip) clip = clips_.get("char_" + id);
    } else {
        clip = clips_.get("word_" + item);
    }
    if (!clip) return false;
    engine_.play_clip(clip);
    return true;
}

void App::push(std::unique_ptr<Screen> s) {
    s->app = this;
    stack_.push_back(std::move(s));
    show_top();
    morse::log::info("open: %s", stack_.back()->title().c_str());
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
    update_keying();
    refresh_status();
    refresh_hints();
}

void App::update_keying() {
    Screen *s = top();
    if (keys_) keys_->set_keying(s && s->keyboard_keying() ? settings_.keyboard_keying : 0);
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
    // Right side: speeds, tone, then icons for the output (Bluetooth),
    // volume and battery, so the title on the left keeps its room.
    std::string icons;
    if (audio_name_ == "Bluetooth") {
        icons += LV_SYMBOL_BLUETOOTH " ";
    } else if (audio_name_ != "Speaker") {
        icons += LV_SYMBOL_WARNING " ";  // no audio
    }
    if (vol_shown_until_ && millis() < vol_shown_until_ && !settings_.muted) {
        icons += std::to_string(settings_.volume) + "% ";
    }
    icons += settings_.muted || settings_.volume == 0 ? LV_SYMBOL_MUTE
             : settings_.volume < 50                    ? LV_SYMBOL_VOLUME_MID
                                                        : LV_SYMBOL_VOLUME_MAX;
    if (battery_ >= 0) {
        const char *b = battery_ > 85   ? LV_SYMBOL_BATTERY_FULL
                        : battery_ > 60 ? LV_SYMBOL_BATTERY_3
                        : battery_ > 35 ? LV_SYMBOL_BATTERY_2
                        : battery_ > 10 ? LV_SYMBOL_BATTERY_1
                                        : LV_SYMBOL_BATTERY_EMPTY;
        icons += std::string(" ") + b;
    }
    char buf[128];
    std::snprintf(buf, sizeof(buf), "%s%d/%d WPM %dHz  %s", fn_shown_ ? "Fn  " : "", settings_.char_wpm,
                  std::min(settings_.effective_wpm, settings_.char_wpm), settings_.tone_hz, icons.c_str());
    lv_label_set_text(status_right_, buf);
    // Long titles (book names) stop short of the right-hand text.
    lv_obj_update_layout(status_right_);
    lv_obj_set_width(status_left_, std::max(40, static_cast<int>(kScreenW - lv_obj_get_width(status_right_) - 14)));
}

void App::settings_changed() {
    settings_.sanitize();
    if (audio_out_) audio_out_->set_buffer_ms(settings_.audio_buffer_ms);
    morse::log::set_debug(settings_.debug_logging);
    engine_.apply(settings_);
    update_keying();
    refresh_status();
    refresh_hints();
    save_due_ms_ = millis() + 1500;
}

void App::handle_key(const KeyEvent &in) {
    KeyEvent ev = in;
    if (audio_box_) {
        // Any key closes the notice; Esc and Enter do nothing else.
        hide_audio_notice();
        if (ev.key == platform::K_ESC || ev.key == platform::K_ENTER) return;
    }
    Screen *s = top();

    // Speed shortcuts work everywhere. Fn+1 and Fn+2: character speed down
    // and up; Fn+3 and Fn+4: effective (Farnsworth) speed. On the
    // CardputerZero, Fn is tapped (sticky), then the digit; the driver sends
    // these as F1..F4, so they never depend on reading the Fn state. (Fn+R
    // arrives as a plain R, which is why the old Fn+Q/W/E/R keys went.) The
    // bracket keys do the same, but there they need Sym.
    {
        int *field = nullptr, step = 0;
        const int k = ev.key;
        if (ev.fn) {
            // Fn+1..4 arrive as F1..F4, codes of their own, so they work
            // however Fn was pressed.
            if (k == '1') { field = &settings_.char_wpm; step = -1; }
            if (k == '2') { field = &settings_.char_wpm; step = 1; }
            if (k == '3') { field = &settings_.effective_wpm; step = -1; }
            if (k == '4') { field = &settings_.effective_wpm; step = 1; }
        } else {
            if (k == '[') { field = &settings_.char_wpm; step = -1; }
            if (k == ']') { field = &settings_.char_wpm; step = 1; }
            if (k == '{') { field = &settings_.effective_wpm; step = -1; }
            if (k == '}') { field = &settings_.effective_wpm; step = 1; }
            // Outside typing, - and = need no modifier at all.
            if (s && !s->wants_text()) {
                if (k == '-') { field = &settings_.char_wpm; step = -1; }
                if (k == '=') { field = &settings_.char_wpm; step = 1; }
            }
        }
        if (field) {
            *field += step;
            if (field == &settings_.char_wpm && settings_.effective_wpm >= settings_.char_wpm - step) {
                // Keep effective speed tracking character speed when they match.
                settings_.effective_wpm = settings_.char_wpm;
            }
            settings_changed();
            return;
        }
    }

    // Outside text entry, F, X, Z and C are the arrows, as in the stock
    // CardputerZero launcher (they carry the arrow legends), so Fn is not
    // needed.
    if (!ev.fn && s && !s->wants_text()) {
        switch (ev.key) {
            case 'F': ev.key = platform::K_UP; break;
            case 'X': ev.key = platform::K_DOWN; break;
            case 'Z': ev.key = platform::K_LEFT; break;
            case 'C': ev.key = platform::K_RIGHT; break;
            default: break;
        }
    }
    morse::log::debug_line("key %s%s", ev.fn ? "Fn+" : "", platform::key_name(ev.key).c_str());

    // Volume works everywhere: Fn+A mute, Fn+S down, Fn+D up (or the
    // keyboard's own volume keys, if the driver sends them).
    int vol_step = 0;
    bool mute = false;
    if (ev.key == platform::K_MUTE || (ev.fn && ev.key == 'A')) mute = true;
    if (ev.key == platform::K_VOLDOWN || (ev.fn && ev.key == 'S')) vol_step = -5;
    if (ev.key == platform::K_VOLUP || (ev.fn && ev.key == 'D')) vol_step = 5;
    if (mute || vol_step) {
        if (mute) {
            settings_.muted = !settings_.muted;
        } else {
            settings_.muted = false;
            settings_.volume = std::clamp(settings_.volume + vol_step, 0, 100);
        }
        vol_shown_until_ = millis() + 2000;
        settings_changed();
        return;
    }

    if (ev.fn) {
        bool handled = true;
        switch (ev.key) {
            case 'G':  // Fn+G: settings from anywhere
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
    if (s && s->on_key(ev)) return;
    if (ev.key == platform::K_ESC) pop();
}

void App::watch_audio(uint32_t now) {
    if (!audio_out_ || now < audio_retry_ms_) return;
    audio_retry_ms_ = now + 2000;
    const bool ok = audio_out_->name() != "No audio" || audio_out_->retry();
    if (audio_name_ != audio_out_->name()) {
        audio_name_ = audio_out_->name();
        refresh_status();
    }
    if (ok) {
        audio_lost_ = audio_told_ = false;
        hide_audio_notice();
        return;
    }
    if (!audio_lost_) {
        audio_lost_ = true;
        audio_lost_ms_ = now;
    }
    // A sound server lets go of an idle card after about 5 s, so wait a
    // little longer than that before bothering anyone.
    if (!audio_told_ && now - audio_lost_ms_ >= 8000) {
        const std::string why = audio_out_->problem();
        if (!why.empty()) show_audio_notice(why);
        audio_told_ = true;
    }
}

void App::show_audio_notice(const std::string &why) {
    hide_audio_notice();
    audio_box_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(audio_box_);
    lv_obj_set_size(audio_box_, 280, 96);
    lv_obj_center(audio_box_);
    lv_obj_set_style_bg_color(audio_box_, color::panel(), 0);
    lv_obj_set_style_bg_opa(audio_box_, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(audio_box_, color::accent(), 0);
    lv_obj_set_style_border_width(audio_box_, 2, 0);
    lv_obj_set_style_radius(audio_box_, 8, 0);
    lv_obj_t *head = label(audio_box_, LV_SYMBOL_WARNING " No sound, still trying", font::body(), color::accent());
    lv_obj_align(head, LV_ALIGN_TOP_MID, 0, 8);
    lv_obj_t *text = label(audio_box_, why.c_str(), font::small(), color::text());
    lv_label_set_long_mode(text, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(text, 256);
    lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(text, LV_ALIGN_TOP_MID, 0, 32);
    // Goes by itself too: with keyboard keying on, keys may not reach us.
    audio_box_until_ = millis() + 12000;
}

void App::hide_audio_notice() {
    if (audio_box_) lv_obj_delete(audio_box_);
    audio_box_ = nullptr;
}

void App::update_esc_hold() {
    if (!esc_box_) {
        esc_box_ = lv_obj_create(lv_layer_top());
        lv_obj_remove_style_all(esc_box_);
        lv_obj_set_size(esc_box_, 236, 56);
        lv_obj_center(esc_box_);
        lv_obj_set_style_bg_color(esc_box_, color::panel(), 0);
        lv_obj_set_style_bg_opa(esc_box_, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(esc_box_, color::accent(), 0);
        lv_obj_set_style_border_width(esc_box_, 2, 0);
        lv_obj_set_style_radius(esc_box_, 8, 0);
        esc_lbl_ = label(esc_box_, "", font::body(), color::text());
        lv_obj_align(esc_lbl_, LV_ALIGN_TOP_MID, 0, 8);
        esc_bar_ = lv_bar_create(esc_box_);
        lv_obj_set_size(esc_bar_, 200, 10);
        lv_obj_align(esc_bar_, LV_ALIGN_BOTTOM_MID, 0, -10);
        lv_bar_set_range(esc_bar_, 0, 3000);
        lv_obj_set_style_bg_color(esc_bar_, color::bar(), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(esc_bar_, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_bg_color(esc_bar_, color::accent(), LV_PART_INDICATOR);
        lv_obj_add_flag(esc_box_, LV_OBJ_FLAG_HIDDEN);
    }
    const uint32_t held = keys_ ? keys_->esc_held_ms() : 0;
    // A tap is just Back; show the pop-up once it looks like a hold.
    if (held < 350) {
        lv_obj_add_flag(esc_box_, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_remove_flag(esc_box_, LV_OBJ_FLAG_HIDDEN);
    char buf[64];
    if (held >= 3000) {
        std::snprintf(buf, sizeof(buf), "Leaving Morse...");
    } else {
        std::snprintf(buf, sizeof(buf), "Hold Esc to leave  %.1f s", (3000 - held) / 1000.0);
    }
    lv_label_set_text(esc_lbl_, buf);
    lv_bar_set_value(esc_bar_, static_cast<int32_t>(std::min<uint32_t>(held, 3000)), LV_ANIM_OFF);
    // The launcher closes the app at 3 s; if nothing does, leave anyway.
    if (held >= 3300) quit_ = true;
}

bool App::route_audio(const std::string &addr, const morse::BtConnectResult &route) {
    if (!audio_out_) return false;
    bool ok = false;
    if (addr.empty()) {
        // With pipewire-alsa, "default" follows the default sink, which is
        // still the headphones if we routed to them.
        if (std::system(morse::speaker_sink_script().c_str()) != 0) morse::log::info("audio: speaker sink not set");
        ok = audio_out_->switch_to("", "Speaker");
    } else if (route.route == "bluealsa" && morse::valid_bt_addr(addr)) {
        ok = audio_out_->switch_to("bluealsa:DEV=" + addr + ",PROFILE=a2dp", "Bluetooth");
    } else if (route.route == "pulse" && !route.sink.empty()) {
        // The sink name was checked to hold only safe characters.
        const std::string cmd = "pactl set-default-sink '" + route.sink + "' >/dev/null 2>&1";
        if (std::system(cmd.c_str()) == 0) {
            ok = audio_out_->switch_to("pulse", "Bluetooth") || audio_out_->switch_to("default", "Bluetooth");
        }
    }
    morse::log::info("audio: route to %s (%s): %s", addr.empty() ? "speaker" : addr.c_str(),
                     route.route.empty() ? "-" : route.route.c_str(), ok ? "ok" : "failed");
    audio_name_ = audio_out_->name();
    refresh_status();
    return ok;
}

void App::reconnect_bluetooth() {
    if (!morse::valid_bt_addr(settings_.bt_addr)) return;
    morse::log::info("bluetooth: reconnecting %s", settings_.bt_addr.c_str());
    bt_job_.start(morse::bt_connect_script(settings_.bt_addr));
}

void App::tick() {
    const uint32_t now = millis();
    update_esc_hold();
    watch_audio(now);
    if (audio_box_ && now >= audio_box_until_) hide_audio_notice();
    static const bool check = [] {
        const char *e = std::getenv("CM_CHECK_LAYOUT");
        return e && *e == '1';
    }();
    if (check && now >= layout_check_ms_) {
        layout_check_ms_ = now + 250;
        lv_obj_update_layout(lv_screen_active());
        check_layout(top() ? top()->title() : "?");
    }
    if (keys_ && keys_->fn_pending() != fn_shown_) {
        fn_shown_ = !fn_shown_;
        refresh_status();
    }
    // Watch the headphones: drop back to the speaker when they go away,
    // and come back to them when they reconnect.
    if (bt_watch_.finished()) {
        const bool up = bt_watch_.output().find("UP") != std::string::npos;
        if (audio_name_ == "Bluetooth" && !up) {
            morse::log::info("bluetooth: %s went away, back to the speaker", settings_.bt_addr.c_str());
            route_audio("");
        } else if (audio_name_ != "Bluetooth" && up && !bt_job_.busy()) {
            morse::log::info("bluetooth: %s is back", settings_.bt_addr.c_str());
            bt_job_.start(morse::bt_connect_script(settings_.bt_addr));
        }
    }
    if (morse::valid_bt_addr(settings_.bt_addr) && !bt_watch_.busy() && !bt_job_.busy() && now >= bt_watch_ms_) {
        bt_watch_ms_ = now + (audio_name_ == "Bluetooth" ? 3000 : 30000);
        bt_watch_.start("bluetoothctl info " + settings_.bt_addr +
                        " 2>/dev/null | grep -q 'Connected: yes' && echo UP || echo DOWN");
    }
    if (bt_job_.finished()) {
        const auto r = morse::parse_bt_connect(bt_job_.output());
        if (!r.detail.empty()) morse::log::info("bluetooth: %s", r.detail.c_str());
        if (r.connected && !r.route.empty()) {
            route_audio(settings_.bt_addr, r);
        } else {
            morse::log::info("bluetooth: %s not in reach, using the speaker", settings_.bt_addr.c_str());
        }
    }
    if (save_due_ms_ && now >= save_due_ms_) {
        save_due_ms_ = 0;
        if (!settings_path_.empty() && !settings_.save(settings_path_)) {
            std::fprintf(stderr, "settings: could not save %s\n", settings_path_.c_str());
        }
    }
    if (vol_shown_until_ && now >= vol_shown_until_) {
        vol_shown_until_ = 0;
        refresh_status();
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
