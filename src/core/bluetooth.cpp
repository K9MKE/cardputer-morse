// SPDX-License-Identifier: GPL-3.0-or-later
#include "bluetooth.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>
#include <thread>

namespace morse {

namespace {

// bluetoothctl colours its output and adds prompts; strip both.
std::string clean_line(std::string s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\x1b') {
            while (i < s.size() && !std::isalpha(static_cast<unsigned char>(s[i]))) ++i;
            continue;
        }
        if (s[i] == '\r' || s[i] == '\x01' || s[i] == '\x02') continue;
        out += s[i];
    }
    size_t a = out.find_first_not_of(" \t");
    if (a == std::string::npos) return "";
    out = out.substr(a);
    // Drop a leading "[bluetooth]# " prompt.
    if (!out.empty() && out[0] == '[') {
        size_t e = out.find("]# ");
        if (e != std::string::npos) out = out.substr(e + 3);
    }
    while (!out.empty() && std::isspace(static_cast<unsigned char>(out.back()))) out.pop_back();
    return out;
}

}  // namespace

bool valid_bt_addr(const std::string &a) {
    if (a.size() != 17) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (i % 3 == 2) {
            if (a[i] != ':') return false;
        } else if (!std::isxdigit(static_cast<unsigned char>(a[i]))) {
            return false;
        }
    }
    return true;
}

std::string bt_status_script() {
    return bt_support_script() + "; command -v bluetoothctl >/dev/null 2>&1 || { echo BT_MISSING; exit 0; }; "
           "bluetoothctl power on >/dev/null 2>&1; "
           "for m in $(bluetoothctl devices 2>/dev/null | awk '/^Device/{print $2}'); do "
           "echo \"== $m\"; bluetoothctl info \"$m\" 2>/dev/null | grep -E 'Name:|Alias:|Paired:|Connected:|Icon:'; "
           "done";
}

std::string bt_scan_script(int seconds) {
    const std::string s = std::to_string(seconds);
    return "command -v bluetoothctl >/dev/null 2>&1 || { echo BT_MISSING; exit 0; }; "
           "bluetoothctl power on >/dev/null 2>&1; "
           "timeout " + std::to_string(seconds + 3) + " bluetoothctl --timeout " + s + " scan on >/dev/null 2>&1; " +
           bt_status_script();
}

std::string bt_connect_script(const std::string &addr) {
    if (!valid_bt_addr(addr)) return "echo RESULT FAIL";
    const std::string a = addr;
    std::string u = addr;
    for (auto &c : u) c = c == ':' ? '_' : c;
    // A device connected before BlueALSA started has no A2DP link:
    // disconnect it so it comes back with audio.
    return "bluetoothctl power on >/dev/null 2>&1; "
           "if bluetoothctl info " + a + " | grep -q 'Connected: yes' && command -v bluealsa-aplay >/dev/null 2>&1 && "
           "! bluealsa-aplay -L 2>/dev/null | grep -qi '" + a + "'; then "
           "bluetoothctl disconnect " + a + " >/dev/null 2>&1; sleep 2; fi; "
           "bluetoothctl info " + a + " | grep -q 'Paired: yes' || "
           "timeout 25 bluetoothctl --timeout 20 pair " + a + " 2>&1 | tail -n 3 | sed 's/^/LOG /'; "
           "bluetoothctl trust " + a + " >/dev/null 2>&1; "
           "bluetoothctl info " + a + " | grep -q 'Connected: yes' || "
           "timeout 20 bluetoothctl --timeout 15 connect " + a + " 2>&1 | tail -n 3 | sed 's/^/LOG /'; "
           "sleep 3; "
           "bluetoothctl info " + a + " | grep -q 'Connected: yes' && echo CONNECTED; "
           // PipeWire first: when it runs, it is the system's sound server.
           "S=$(pactl list short sinks 2>/dev/null | awk '{print $2}' | grep -i 'bluez.*" + u + "' | head -n 1); "
           "[ -n \"$S\" ] && echo \"ROUTE pulse $S\"; "
           "bluealsa-aplay -L 2>/dev/null | grep -qi '" + a + "' && echo ROUTE bluealsa; "
           "echo RESULT";
}

BtConnectResult parse_bt_connect(const std::string &text) {
    BtConnectResult r;
    std::stringstream ss(text);
    std::string raw;
    while (std::getline(ss, raw)) {
        const std::string line = clean_line(raw);
        if (line == "CONNECTED") {
            r.connected = true;
        } else if (line.rfind("ROUTE ", 0) == 0 && r.route.empty()) {
            std::stringstream ls(line.substr(6));
            ls >> r.route >> r.sink;
            if (r.route != "bluealsa" && r.route != "pulse") r.route.clear();
            // A sink name only of safe characters, as it goes to pactl.
            if (r.sink.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-:") !=
                std::string::npos) {
                r.sink.clear();
                if (r.route == "pulse") r.route.clear();
            }
        } else if (line.rfind("LOG ", 0) == 0) {
            if (!r.detail.empty()) r.detail += " / ";
            r.detail += line.substr(4);
        }
    }
    if (!r.connected) r.route.clear();
    return r;
}

std::string speaker_sink_script() {
    return "case \"$(pactl get-default-sink 2>/dev/null)\" in bluez*) "
           "S=$(pactl list short sinks 2>/dev/null | awk '{print $2}' | grep -vi 'bluez\\|hdmi' | head -n 1); "
           "[ -n \"$S\" ] && pactl set-default-sink \"$S\" >/dev/null 2>&1;; esac";
}

std::string bt_support_script() {
    return "command -v bluetoothctl >/dev/null 2>&1 && echo HAVE bluez; "
           "command -v bluealsa >/dev/null 2>&1 && echo HAVE bluealsa-installed; "
           "(pgrep -x bluealsa || pgrep -x bluealsad) >/dev/null 2>&1 && echo HAVE bluealsa; "
           "pactl info >/dev/null 2>&1 && echo HAVE pulse; "
           "true";
}

BtSupport parse_bt_support(const std::string &text) {
    BtSupport s;
    std::stringstream ss(text);
    std::string raw;
    while (std::getline(ss, raw)) {
        const std::string line = clean_line(raw);
        if (line == "HAVE bluez") s.bluez = true;
        if (line == "HAVE bluealsa") s.bluealsa = true;
        if (line == "HAVE bluealsa-installed") s.installed_bluealsa = true;
        if (line == "HAVE pulse") s.pulse = true;
    }
    return s;
}

std::string bt_install_script() {
    // With PipeWire running, its own Bluetooth module does the job, and
    // BlueALSA alongside it fights over the headphones: use PipeWire's and
    // stop BlueALSA. Without PipeWire, install BlueALSA.
    return "export DEBIAN_FRONTEND=noninteractive; S=''; [ \"$(id -u)\" = 0 ] || S='sudo -n'; "
           "if pactl info >/dev/null 2>&1; then "
           "{ $S apt-get install -y -qq bluez libspa-0.2-bluetooth; "
           "$S systemctl disable --now bluealsa 2>/dev/null; "
           "systemctl --user restart wireplumber; sleep 3; } 2>&1 | tail -n 4 | sed 's/^/LOG /'; "
           "(pgrep -x bluealsa || pgrep -x bluealsad) >/dev/null 2>&1 && echo FAIL || echo OK; "
           "else "
           "{ $S apt-get update -qq && $S apt-get install -y -qq bluez bluez-alsa-utils && "
           "$S systemctl enable --now bluealsa && sleep 2; } 2>&1 | tail -n 4 | sed 's/^/LOG /'; "
           "(pgrep -x bluealsa || pgrep -x bluealsad) >/dev/null 2>&1 && echo OK || echo FAIL; fi";
}

std::string bt_disconnect_script(const std::string &addr) {
    if (!valid_bt_addr(addr)) return "echo FAIL";
    return "timeout 10 bluetoothctl disconnect " + addr + " >/dev/null 2>&1 && echo OK || echo FAIL";
}

std::string bt_forget_script(const std::string &addr) {
    if (!valid_bt_addr(addr)) return "echo FAIL";
    // Disconnect first, remove (twice if needed: a one-shot bluetoothctl
    // can exit before it has loaded the device), then check it is gone.
    const std::string a = addr;
    return "timeout 10 bluetoothctl disconnect " + a + " >/dev/null 2>&1; sleep 1; "
           "timeout 10 bluetoothctl remove " + a + " 2>&1 | tail -n 1 | sed 's/^/LOG /'; "
           "bluetoothctl devices 2>/dev/null | grep -qi '" + a + "' && { sleep 2; "
           "timeout 10 bluetoothctl remove " + a + " 2>&1 | tail -n 1 | sed 's/^/LOG /'; }; "
           "bluetoothctl devices 2>/dev/null | grep -qi '" + a + "' && echo FAIL || echo OK";
}

std::vector<BtDevice> parse_bt_status(const std::string &text, bool *missing) {
    std::vector<BtDevice> out;
    if (missing) *missing = text.find("BT_MISSING") != std::string::npos;
    std::stringstream ss(text);
    std::string raw;
    bool current = false;  // the last "==" line named a valid device
    while (std::getline(ss, raw)) {
        const std::string line = clean_line(raw);
        if (line.rfind("== ", 0) == 0) {
            BtDevice d;
            d.addr = line.substr(3);
            current = valid_bt_addr(d.addr);
            if (current) out.push_back(d);
            continue;
        }
        if (!current) continue;
        auto &d = out.back();
        auto value = [&](const char *key) -> const char * {
            const size_t n = std::char_traits<char>::length(key);
            return line.compare(0, n, key) == 0 ? line.c_str() + n : nullptr;
        };
        if (const char *v = value("Name: ")) {
            d.name = v;
        } else if (const char *v = value("Alias: ")) {
            if (d.name.empty()) d.name = v;
        } else if (const char *v = value("Paired: ")) {
            d.paired = std::string(v) == "yes";
        } else if (const char *v = value("Connected: ")) {
            d.connected = std::string(v) == "yes";
        } else if (const char *v = value("Icon: ")) {
            d.icon = v;
        }
    }
    for (auto &d : out) {
        if (d.name.empty()) d.name = d.addr;
    }
    std::stable_sort(out.begin(), out.end(), [](const BtDevice &a, const BtDevice &b) {
        if (a.connected != b.connected) return a.connected;
        if (a.audio() != b.audio()) return a.audio();
        if (a.paired != b.paired) return a.paired;
        return a.name < b.name;
    });
    return out;
}

void AsyncCommand::start(const std::string &cmd) {
    auto st = std::make_shared<State>();
    state_ = st;
    std::thread([st, cmd] {
        std::string out;
        if (FILE *f = popen(("( " + cmd + " ) 2>&1").c_str(), "r")) {
            char buf[512];
            size_t n;
            while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
            pclose(f);
        }
        st->out = std::move(out);
        st->done = true;
    }).detach();
}

bool AsyncCommand::finished() {
    if (!state_ || !state_->done) return false;
    out_ = std::move(state_->out);
    state_.reset();
    return true;
}

}  // namespace morse
