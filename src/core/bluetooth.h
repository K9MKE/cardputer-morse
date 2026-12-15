// SPDX-License-Identifier: GPL-3.0-or-later
// Bluetooth headphones through BlueZ's bluetoothctl, so the Cardputer can
// play silently into a pair of headphones.
#pragma once

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace morse {

struct BtDevice {
    std::string addr, name, icon;
    bool paired = false, connected = false;
    bool audio() const { return icon.rfind("audio", 0) == 0; }
};

// Shell script that prints every known device's details for
// parse_bt_status(), or BT_MISSING if bluetoothctl is not installed.
std::string bt_status_script();
// Script to scan for `seconds`, then print the status.
std::string bt_scan_script(int seconds);
// Scripts to pair, trust and connect, or disconnect, one device. They end
// with a line "OK" or "FAIL".
std::string bt_connect_script(const std::string &addr);
std::string bt_disconnect_script(const std::string &addr);
std::string bt_forget_script(const std::string &addr);

// Parse the status output. Audio devices come first, then by name.
// `missing` is set when bluetoothctl is not installed.
std::vector<BtDevice> parse_bt_status(const std::string &text, bool *missing = nullptr);

// True if `addr` looks like AA:BB:CC:DD:EE:FF.
bool valid_bt_addr(const std::string &addr);

// Runs a shell command on a thread; poll finished() from the UI.
class AsyncCommand {
public:
    void start(const std::string &cmd);
    bool busy() const { return state_ && !state_->done; }
    bool finished();  // true once, when it has finished; then read output()
    const std::string &output() const { return out_; }

private:
    struct State {
        std::atomic<bool> done{false};
        std::string out;
    };
    std::shared_ptr<State> state_;
    std::string out_;
};

}  // namespace morse
