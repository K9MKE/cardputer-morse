// SPDX-License-Identifier: GPL-3.0-or-later
// Decode screens: live decoding from the mic or the headset jack, and the
// saved decode logs.
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>

#include "core/cw_decoder.h"
#include "core/decode_log.h"
#include "core/log.h"
#include "ui/app.h"
#include "ui/theme.h"

namespace ui {

using platform::KeyEvent;

namespace {

constexpr int kSpecH = 24;
const char *kChannelNames[] = {"Auto", "Left", "Right"};

class DecodeScreen : public Screen {
public:
    ~DecodeScreen() override {
        if (app && app->audio_in()) app->audio_in()->stop();
        log_.stop();
    }

    std::string title() const override { return log_.active() ? "Decode  REC" : "Decode"; }
    std::string hints() const override { return "Z/C tune  Ent auto  F/X squelch  Tab input  L log"; }

    void build(lv_obj_t *c) override {
        freq_ = label(c, "", font::small(), color::accent());
        lv_obj_set_pos(freq_, 4, 2);
        wpm_ = label(c, "", font::small(), color::text());
        lv_obj_set_pos(wpm_, 98, 2);
        snr_ = label(c, "", font::small(), color::muted());
        lv_obj_set_pos(snr_, 160, 2);
        pattern_ = label(c, "", font::small(), color::accent());
        lv_obj_set_pos(pattern_, 262, 2);
        led_ = lv_obj_create(c);
        lv_obj_remove_style_all(led_);
        lv_obj_set_size(led_, 10, 10);
        lv_obj_set_pos(led_, 304, 3);
        lv_obj_set_style_radius(led_, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(led_, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(led_, color::panel(), 0);

        canvas_ = lv_canvas_create(c);
        lv_canvas_set_buffer(canvas_, canvas_buf_, kScreenW, kSpecH, LV_COLOR_FORMAT_RGB565);
        lv_obj_set_pos(canvas_, 0, 18);
        lv_canvas_fill_bg(canvas_, color::bar(), LV_OPA_COVER);

        text_box_ = box(c, 4, 46, kScreenW - 8, kContentH - 48);
        text_lbl_ = label(text_box_, "", font::large(), color::text());
        lv_label_set_long_mode(text_lbl_, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(text_lbl_, kScreenW - 8);
        lv_obj_align(text_lbl_, LV_ALIGN_BOTTOM_LEFT, 0, 0);

        if (!started_) start();
        refresh_text();
    }

    bool on_key(const KeyEvent &ev) override {
        auto &s = app->settings();
        switch (ev.key) {
            case platform::K_LEFT:
            case platform::K_RIGHT: {
                const double step = ev.key == platform::K_LEFT ? -10 : 10;
                std::lock_guard<std::mutex> lk(mu_);
                const double f = decoders_.empty() ? 600 : decoders_[active_]->status().freq_hz;
                for (auto &d : decoders_) d->set_manual_freq(std::clamp(f + step, 250.0, 1250.0));
                return true;
            }
            case platform::K_ENTER: {
                std::lock_guard<std::mutex> lk(mu_);
                for (auto &d : decoders_) d->set_manual_freq(0);
                return true;
            }
            case platform::K_UP:
            case platform::K_DOWN:
                s.decode_squelch_db += ev.key == platform::K_UP ? 1 : -1;
                app->settings_changed();
                apply_squelch();
                return true;
            case platform::K_TAB:
                s.decode_channel = (s.decode_channel + 1) % 3;
                app->settings_changed();
                if (s.decode_channel) active_ = std::min<size_t>(s.decode_channel - 1, decoders_.size() - 1);
                return true;
            case platform::K_BACKSPACE:
                shown_.clear();
                refresh_text();
                return true;
            case 'L':
                s.decode_log = !s.decode_log;
                app->settings_changed();
                update_log();
                return true;
            default: return false;
        }
    }

    void tick() override {
        const uint32_t now = App::millis();
        if (now < next_ui_) return;
        next_ui_ = now + 80;
        if (decoders_.empty()) return;

        std::string add;
        morse::CwStatus st;
        std::vector<float> spec;
        double lo_hz = 300, hi_hz = 1200;
        {
            std::lock_guard<std::mutex> lk(mu_);
            choose_channel(now);
            for (size_t i = 0; i < decoders_.size(); ++i) {
                std::string t = decoders_[i]->take_text();
                if (i == active_) add = t;
            }
            st = decoders_[active_]->status();
            decoders_[active_]->spectrum(spec, lo_hz, hi_hz);
        }
        if (!add.empty()) {
            shown_ += add;
            if (shown_.size() > 400) shown_.erase(0, shown_.size() - 300);
            refresh_text();
            char tag[48];
            std::snprintf(tag, sizeof(tag), "%.0f Hz %.0f WPM", st.freq_hz, st.wpm);
            log_.append(add, tag, std::time(nullptr));
        }

        char buf[48];
        if (st.locked) {
            std::snprintf(buf, sizeof(buf), "%.0f Hz %s", st.freq_hz, st.manual ? "man" : "auto");
        } else {
            std::snprintf(buf, sizeof(buf), "Listening...");
        }
        lv_label_set_text(freq_, buf);
        if (st.locked && !st.squelched) {
            std::snprintf(buf, sizeof(buf), "%.0f WPM", st.wpm);
        } else {
            buf[0] = '\0';
        }
        lv_label_set_text(wpm_, buf);
        std::string ch;
        if (decoders_.size() > 1) {
            const int sel = app->settings().decode_channel;
            ch = std::string(" ") + kChannelNames[sel] + (sel ? "" : (active_ ? " R" : " L"));
        }
        std::snprintf(buf, sizeof(buf), "SNR %.0f/%d%s", st.snr_db, app->settings().decode_squelch_db, ch.c_str());
        lv_label_set_text(snr_, buf);
        lv_obj_set_style_text_color(snr_, st.squelched ? color::muted() : color::good(), 0);
        lv_label_set_text(pattern_, st.pattern.c_str());
        lv_obj_set_style_bg_color(led_, st.mark ? color::good() : color::panel(), 0);
        draw_spectrum(spec, lo_hz, hi_hz, st);
    }

private:
    void start() {
        started_ = true;
        auto *in = app->audio_in();
        if (in) {
            // The decoders need the rate, so open first, then make them.
            bool ok = in->start([this](const float *x, size_t frames, int ch) { feed(x, frames, ch); });
            if (ok) {
                std::lock_guard<std::mutex> lk(mu_);
                for (int i = 0; i < std::max(1, in->channels()); ++i) {
                    decoders_.push_back(std::make_unique<morse::CwDecoder>(in->rate()));
                }
                ready_ = true;
                morse::log::info("decode: %s", in->describe().c_str());
            }
        }
        if (decoders_.empty()) {
            lv_label_set_text(text_lbl_, "No microphone found. See About for the log.");
            lv_obj_set_style_text_color(text_lbl_, color::bad(), 0);
            return;
        }
        apply_squelch();
        const int chs = app->settings().decode_channel;
        if (chs) active_ = std::min<size_t>(chs - 1, decoders_.size() - 1);
        update_log();
    }

    // Capture thread.
    void feed(const float *x, size_t frames, int ch) {
        std::lock_guard<std::mutex> lk(mu_);
        if (!ready_) return;
        const size_t nd = decoders_.size();
        if (nd == 1 && ch == 1) {
            decoders_[0]->process(x, frames);
            return;
        }
        chan_.resize(frames);
        for (size_t d = 0; d < nd; ++d) {
            const int c = std::min<int>(static_cast<int>(d), ch - 1);
            for (size_t i = 0; i < frames; ++i) chan_[i] = x[i * ch + c];
            decoders_[d]->process(chan_.data(), frames);
        }
    }

    // In Auto, follow the channel that hears the signal best.
    void choose_channel(uint32_t now) {
        if (decoders_.size() < 2 || app->settings().decode_channel != 0) return;
        const auto a = decoders_[active_]->status();
        const size_t other = 1 - active_;
        const auto b = decoders_[other]->status();
        const bool better = !b.squelched && (a.squelched || b.snr_db > a.snr_db + 3);
        if (!better) {
            better_since_ = 0;
            return;
        }
        if (!better_since_) better_since_ = now;
        if (now - better_since_ > 1000) {
            active_ = other;
            better_since_ = 0;
            morse::log::info("decode: switched to the %s channel", active_ ? "right" : "left");
        }
    }

    void apply_squelch() {
        std::lock_guard<std::mutex> lk(mu_);
        for (auto &d : decoders_) d->set_squelch_db(app->settings().decode_squelch_db);
    }

    void update_log() {
        const bool want = app->settings().decode_log && !decoders_.empty();
        if (want && !log_.active()) {
            const std::string dir = morse::DecodeLog::default_dir();
            if (log_.start(dir, "input: " + app->audio_in()->describe())) {
                morse::log::info("decode log: %s", log_.path().c_str());
            } else {
                morse::log::info("decode log: cannot write in %s", dir.c_str());
            }
        } else if (!want && log_.active()) {
            log_.stop();
        }
        app->refresh_status();
    }

    void refresh_text() {
        lv_label_set_text(text_lbl_, shown_.c_str());
        lv_obj_align(text_lbl_, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    }

    void draw_spectrum(const std::vector<float> &db, double lo_hz, double hi_hz, const morse::CwStatus &st) {
        lv_canvas_fill_bg(canvas_, color::bar(), LV_OPA_COVER);
        if (db.empty()) return;
        const lv_color_t bar_c = lv_color_hex(0x3A6EA5), peak_c = color::text();
        for (int x = 0; x < kScreenW; ++x) {
            const size_t b = std::min(db.size() - 1, static_cast<size_t>(x) * db.size() / kScreenW);
            const int h = std::clamp(static_cast<int>(db[b] * kSpecH / 36.0f), 0, kSpecH);
            for (int y = kSpecH - h; y < kSpecH; ++y) {
                lv_canvas_set_px(canvas_, x, y, db[b] > 18 ? peak_c : bar_c, LV_OPA_COVER);
            }
        }
        if (st.locked && hi_hz > lo_hz) {
            const int x = static_cast<int>((st.freq_hz - lo_hz) / (hi_hz - lo_hz) * kScreenW);
            for (int y = 0; y < kSpecH; ++y) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if (x + dx >= 0 && x + dx < kScreenW && (dx == 0 || y < 4)) {
                        lv_canvas_set_px(canvas_, x + dx, y, color::accent(), LV_OPA_COVER);
                    }
                }
            }
        }
        lv_obj_invalidate(canvas_);
    }

    std::mutex mu_;
    std::vector<std::unique_ptr<morse::CwDecoder>> decoders_;
    std::vector<float> chan_;
    size_t active_ = 0;
    bool ready_ = false, started_ = false;
    uint32_t better_since_ = 0, next_ui_ = 0;
    std::string shown_;
    morse::DecodeLog log_;
    uint8_t canvas_buf_[kScreenW * kSpecH * 2];
    lv_obj_t *freq_ = nullptr, *wpm_ = nullptr, *snr_ = nullptr, *pattern_ = nullptr, *led_ = nullptr;
    lv_obj_t *canvas_ = nullptr, *text_box_ = nullptr, *text_lbl_ = nullptr;
};

// ------------------------------------------------------------ text viewer
class TextViewScreen : public Screen {
public:
    TextViewScreen(std::string name, std::string text) : name_(std::move(name)), text_(std::move(text)) {}
    std::string title() const override { return name_; }
    std::string hints() const override { return "Up/Down scroll  Esc back"; }
    void build(lv_obj_t *c) override {
        list_ = box(c, 0, 0, kScreenW, kContentH);
        lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_pad_all(list_, 6, 0);
        lv_obj_t *l = label(list_, text_.c_str(), font::body(), color::text());
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(l, kScreenW - 12);
        lv_obj_update_layout(list_);
        lv_obj_scroll_to_y(list_, LV_COORD_MAX, LV_ANIM_OFF);  // newest at the bottom
    }
    bool on_key(const KeyEvent &ev) override {
        if (ev.key == platform::K_UP) {
            lv_obj_scroll_by_bounded(list_, 0, 60, LV_ANIM_OFF);
            return true;
        }
        if (ev.key == platform::K_DOWN) {
            lv_obj_scroll_by_bounded(list_, 0, -60, LV_ANIM_OFF);
            return true;
        }
        return false;
    }

private:
    std::string name_, text_;
    lv_obj_t *list_ = nullptr;
};

// ------------------------------------------------------------ saved logs
class SavedDecodesScreen : public Screen {
public:
    std::string title() const override { return "Saved decodes"; }
    std::string hints() const override { return "Up/Down pick  Enter open  Esc back"; }

    void build(lv_obj_t *c) override {
        files_ = morse::DecodeLog::list(morse::DecodeLog::default_dir());
        list_ = box(c, 0, 0, kScreenW, kContentH);
        lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(list_, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_style_pad_all(list_, 4, 0);
        lv_obj_set_style_pad_row(list_, 2, 0);
        lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
        rows_.clear();
        if (files_.empty()) {
            lv_obj_t *l = label(list_,
                                "No saved decodes yet. Press L on the decode screen to start saving. "
                                "Files go to ~/morse-decodes.",
                                font::body(), color::muted());
            lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
            lv_obj_set_width(l, kScreenW - 16);
            return;
        }
        for (const auto &f : files_) {
            lv_obj_t *row = lv_obj_create(list_);
            lv_obj_remove_style_all(row);
            lv_obj_set_size(row, kScreenW - 8, 24);
            lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_t *n = label(row, pretty(f).c_str(), font::body(), color::text());
            lv_obj_align(n, LV_ALIGN_LEFT_MID, 10, 0);
            lv_obj_t *sz = label(row, size_text(f).c_str(), font::small(), color::muted());
            lv_obj_align(sz, LV_ALIGN_RIGHT_MID, -10, 0);
            rows_.push_back(row);
        }
        select(sel_);
    }

    bool on_key(const KeyEvent &ev) override {
        if (files_.empty()) return false;
        switch (ev.key) {
            case platform::K_UP: select(sel_ - 1); return true;
            case platform::K_DOWN: select(sel_ + 1); return true;
            case platform::K_ENTER: {
                std::ifstream f(files_[sel_]);
                std::stringstream ss;
                ss << f.rdbuf();
                std::string t = ss.str();
                if (t.size() > 6000) t = "...\n" + t.substr(t.size() - 6000);
                app->push(std::make_unique<TextViewScreen>(pretty(files_[sel_]), t));
                return true;
            }
            default: return false;
        }
    }

private:
    static std::string pretty(const std::string &path) {
        // .../decode-20261215-105803.txt -> 2026-12-15 10:58
        const auto n = path.substr(path.find_last_of('/') + 1);
        if (n.size() < 22) return n;
        return n.substr(7, 4) + "-" + n.substr(11, 2) + "-" + n.substr(13, 2) + " " + n.substr(16, 2) + ":" +
               n.substr(18, 2);
    }
    static std::string size_text(const std::string &path) {
        std::ifstream f(path, std::ios::ate | std::ios::binary);
        const auto sz = static_cast<long>(f.tellg());
        char b[24];
        if (sz < 1024) {
            std::snprintf(b, sizeof(b), "%ld B", std::max(0L, sz));
        } else {
            std::snprintf(b, sizeof(b), "%.1f KB", sz / 1024.0);
        }
        return b;
    }
    void select(int i) {
        if (rows_.empty()) return;
        sel_ = std::clamp(i, 0, static_cast<int>(rows_.size()) - 1);
        for (size_t k = 0; k < rows_.size(); ++k) set_focused(rows_[k], static_cast<int>(k) == sel_);
        lv_obj_scroll_to_view(rows_[sel_], LV_ANIM_OFF);
    }

    std::vector<std::string> files_;
    std::vector<lv_obj_t *> rows_;
    lv_obj_t *list_ = nullptr;
    int sel_ = 0;
};

}  // namespace

std::unique_ptr<Screen> make_decode_screen() { return std::make_unique<DecodeScreen>(); }
std::unique_ptr<Screen> make_saved_decodes_screen() { return std::make_unique<SavedDecodesScreen>(); }

}  // namespace ui
