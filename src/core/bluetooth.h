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
// Script to pair, trust and connect one device and check that an audio
// route to it exists. Read its output with parse_bt_connect().
std::string bt_connect_script(const std::string &addr);
// Scripts that end with a line "OK" or "FAIL".
std::string bt_disconnect_script(const std::string &addr);
std::string bt_forget_script(const std::string &addr);

// Parse the status output. Audio devices come first, then by name.
// `missing` is set when bluetoothctl is not installed.
std::vector<BtDevice> parse_bt_status(const std::string &text, bool *missing = nullptr);

// What the device has for Bluetooth audio. A2DP needs BlueALSA (plain
// ALSA systems such as Raspberry Pi OS Lite) or PulseAudio/PipeWire.
struct BtSupport {
    bool bluez = false;     // bluetoothctl installed
    bool bluealsa = false;  // BlueALSA daemon running
    bool pulse = false;     // PulseAudio or PipeWire answering pactl
    bool installed_bluealsa = false;  // BlueALSA installed (maybe not running)
    bool ready() const { return bluez && (bluealsa || pulse); }
};
// Script whose output parse_bt_support() reads; also prints the status.
std::string bt_support_script();
BtSupport parse_bt_support(const std::string &text);
// Install BlueZ and BlueALSA with apt and start BlueALSA (needs root or
// password-less sudo, and a network). Ends with "OK" or "FAIL".
std::string bt_install_script();

// Result of bt_connect_script().
struct BtConnectResult {
    bool connected = false;  // the headphones are connected
    std::string route;       // "bluealsa" or "pulse"; empty: no audio route
    std::string sink;        // PulseAudio/PipeWire sink name
    std::string detail;      // last lines of bluetoothctl output, for the log
};
BtConnectResult parse_bt_connect(const std::string &text);
// Script to make the speaker PulseAudio/PipeWire's default sink again, if
// Bluetooth headphones are. Does nothing where there is no sound server.
std::string speaker_sink_script();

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
