// SPDX-License-Identifier: GPL-3.0-or-later
// Settings > Bluetooth audio: find, pair and use Bluetooth headphones for
// silent practice.
#include <algorithm>
#include <string>
#include <vector>

#include "core/bluetooth.h"
#include "core/log.h"
#include "ui/app.h"
#include "ui/theme.h"

namespace ui {

using platform::KeyEvent;

namespace {

class BluetoothScreen : public Screen {
public:
    std::string title() const override { return "Bluetooth audio"; }
    std::string hints() const override { return "Enter use/stop  Tab scan  I install  Del forget"; }

    void build(lv_obj_t *c) override {
        list_ = box(c, 0, 0, kScreenW, kContentH - 30);
        lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(list_, LV_SCROLLBAR_MODE_OFF);
        lv_obj_set_style_pad_all(list_, 4, 0);
        lv_obj_set_style_pad_row(list_, 2, 0);
        lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
        msg_ = label(c, "", font::small(), color::muted());
        lv_label_set_long_mode(msg_, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(msg_, kScreenW - 16);
        lv_obj_align(msg_, LV_ALIGN_BOTTOM_LEFT, 8, -2);
        fill();
        if (!loaded_) {
            loaded_ = true;
            run(morse::bt_status_script(), Job::List, "Looking for paired devices...");
        }
    }

    bool on_key(const KeyEvent &ev) override {
        const int n = static_cast<int>(rows_.size());
        switch (ev.key) {
            case platform::K_UP: select(sel_ - 1); return true;
            case platform::K_DOWN: select(sel_ + 1); return true;
            case platform::K_TAB:
                if (!job_.busy()) run(morse::bt_scan_script(10), Job::List, "Scanning for 10 s. Put the headphones in pairing mode.");
                return true;
            case platform::K_ENTER: activate(); return true;
            case 'I':
                if (!job_.busy()) {
                    run(morse::bt_install_script(), Job::Install,
                        "Installing Bluetooth audio (BlueALSA). Needs Wi-Fi; about a minute...");
                }
                return true;
            case platform::K_BACKSPACE:
                if (job_.busy() || sel_ < 1 || sel_ >= n) return true;
                target_ = devices_[sel_ - 1].addr;
                if (target_ == app->settings().bt_addr) use("");
                run(morse::bt_forget_script(target_), Job::Forget, "Forgetting " + devices_[sel_ - 1].name + "...");
                return true;
            default: return false;
        }
    }

    void tick() override {
        if (!job_.finished()) return;
        const std::string &out = job_.output();
        const bool ok = out.find("\nOK") != std::string::npos || out.rfind("OK", 0) == 0;
        switch (job_kind_) {
            case Job::List: {
                bool missing = false;
                devices_ = morse::parse_bt_status(out, &missing);
                support_ = morse::parse_bt_support(out);
                morse::log::info("bluetooth: bluez %d, bluealsa %d (installed %d), pulse %d", support_.bluez,
                                 support_.bluealsa, support_.installed_bluealsa, support_.pulse);
                fill();
                if (keep_message_) {
                    keep_message_ = false;
                } else if (support_.bluealsa && support_.pulse) {
                    message("Two Bluetooth audio services are running and fight over the headphones. Press I to "
                            "stop BlueALSA, or run: sudo systemctl disable --now bluealsa");
                } else if (missing || !support_.ready()) {
                    message("Bluetooth audio isn't set up on this device yet. Press I to install it (needs Wi-Fi).");
                } else if (devices_.empty()) {
                    message("No devices yet. Put the headphones in pairing mode and press Tab to scan.");
                } else {
                    message(note());
                }
                break;
            }
            case Job::Connect: {
                const auto r = morse::parse_bt_connect(out);
                morse::log::info("bluetooth: connect %s: connected %d, route %s %s; %s", target_.c_str(), r.connected,
                                 r.route.c_str(), r.sink.c_str(), r.detail.c_str());
                std::string m;
                if (!r.connected) {
                    m = "Could not connect. Put the headphones in pairing mode, keep them close, and try again.";
                } else if (r.route.empty()) {
                    m = support_.ready() ? "Connected, but the headphones offer no audio link. Turn them off and on, then try again."
                                         : "Connected, but Bluetooth audio isn't set up. Press I to install it.";
                } else if (use(target_, r)) {
                    m = "Playing through Bluetooth. Sidetone lags a little, so key by feel.";
                } else {
                    m = "Connected, but the audio would not open. The log has details.";
                }
                run(morse::bt_status_script(), Job::List, "");
                message(m);
                keep_message_ = true;
                break;
            }
            case Job::Install:
                morse::log::info("bluetooth: install: %s", out.c_str());
                run(morse::bt_status_script(), Job::List, "");
                message(ok ? "Bluetooth audio is set up. Pick your headphones (Tab to scan)."
                           : support_.pulse ? "Needs a password: run  sudo systemctl disable --now bluealsa  then try again."
                                            : "Install failed. Check Wi-Fi, or run: sudo apt install bluez-alsa-utils");
                keep_message_ = true;
                break;
            case Job::Forget:
                morse::log::info("bluetooth: forget %s: %s", target_.c_str(), ok ? "ok" : out.c_str());
                run(morse::bt_status_script(), Job::List, "");
                message(ok ? "Forgotten. To use them again, put them in pairing mode and press Tab."
                           : "Could not forget them. Turn the headphones off and press Del again.");
                keep_message_ = true;
                break;
            case Job::Disconnect:
                run(morse::bt_status_script(), Job::List, "");
                break;
        }
    }

private:
    enum class Job { List, Connect, Disconnect, Forget, Install };

    std::string note() const {
        return app->audio_name() == "Bluetooth" ? "Playing through Bluetooth. Sidetone lags a little over Bluetooth."
                                                : "Enter on headphones to pair and use them. Tab scans for new ones.";
    }

    void message(const std::string &m) { lv_label_set_text(msg_, m.c_str()); }

    void run(const std::string &script, Job kind, const std::string &m) {
        job_kind_ = kind;
        job_.start(script);
        if (!m.empty()) message(m);
    }

    // Row 0 is "Use the speaker"; then the devices.
    void fill() {
        lv_obj_clean(list_);
        rows_.clear();
        add_row("Use the speaker", app->audio_name() == "Speaker" ? "in use" : "");
        const std::string &mine = app->settings().bt_addr;
        for (const auto &d : devices_) {
            std::string tag = d.connected ? "connected" : d.paired ? "paired" : "";
            if (d.addr == mine && app->audio_name() == "Bluetooth") tag = "in use";
            if (!d.audio() && tag.empty()) tag = "not audio?";
            add_row(d.name, tag);
        }
        select(sel_);
    }

    void add_row(const std::string &name, const std::string &tag) {
        lv_obj_t *row = lv_obj_create(list_);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, kScreenW - 8, 22);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *n = label(row, name.c_str(), font::body(), color::text());
        lv_label_set_long_mode(n, LV_LABEL_LONG_DOT);
        lv_obj_set_size(n, kScreenW - 110, 18);
        lv_obj_align(n, LV_ALIGN_LEFT_MID, 8, 0);
        if (!tag.empty()) {
            lv_obj_t *t = label(row, tag.c_str(), font::small(), tag == "in use" ? color::good() : color::muted());
            lv_obj_align(t, LV_ALIGN_RIGHT_MID, -8, 0);
        }
        rows_.push_back(row);
    }

    void select(int i) {
        if (rows_.empty()) return;
        sel_ = std::clamp(i, 0, static_cast<int>(rows_.size()) - 1);
        for (size_t k = 0; k < rows_.size(); ++k) set_focused(rows_[k], static_cast<int>(k) == sel_);
        lv_obj_scroll_to_view(rows_[sel_], LV_ANIM_OFF);
    }

    void activate() {
        if (job_.busy()) return;
        if (sel_ == 0) {
            use("");
            message("Playing through the speaker.");
            return;
        }
        const auto &d = devices_[sel_ - 1];
        target_ = d.addr;
        const bool in_use = d.addr == app->settings().bt_addr && app->audio_name() == "Bluetooth";
        if (in_use) {
            use("");
            run(morse::bt_disconnect_script(d.addr), Job::Disconnect, "Disconnected. Playing through the speaker.");
            return;
        }
        if (!support_.ready()) {
            message("Bluetooth audio isn't set up on this device yet. Press I to install it (needs Wi-Fi).");
            return;
        }
        run(morse::bt_connect_script(d.addr), Job::Connect, "Connecting to " + d.name + "... (up to 30 s)");
    }

    // Route sound and remember the choice for next start.
    bool use(const std::string &addr, const morse::BtConnectResult &route = {}) {
        const bool ok = app->route_audio(addr, route);
        if (ok || addr.empty()) {
            app->settings().bt_addr = addr;
            app->settings_changed();
        }
        fill();
        return ok;
    }

    std::vector<morse::BtDevice> devices_;
    morse::AsyncCommand job_;
    morse::BtSupport support_;
    bool keep_message_ = false;
    Job job_kind_ = Job::List;
    std::string target_;
    std::vector<lv_obj_t *> rows_;
    lv_obj_t *list_ = nullptr, *msg_ = nullptr;
    int sel_ = 0;
    bool loaded_ = false;
};

}  // namespace

std::unique_ptr<Screen> make_bluetooth_screen() { return std::make_unique<BluetoothScreen>(); }

}  // namespace ui
