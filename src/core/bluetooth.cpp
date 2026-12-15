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
    return "command -v bluetoothctl >/dev/null 2>&1 || { echo BT_MISSING; exit 0; }; "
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
    if (!valid_bt_addr(addr)) return "echo FAIL";
    return "bluetoothctl power on >/dev/null 2>&1; "
           "bluetoothctl info " + addr + " | grep -q 'Paired: yes' || "
           "timeout 25 bluetoothctl --timeout 20 pair " + addr + " >/dev/null 2>&1; "
           "bluetoothctl trust " + addr + " >/dev/null 2>&1; "
           "timeout 20 bluetoothctl --timeout 15 connect " + addr + " >/dev/null 2>&1; "
           "sleep 2; bluetoothctl info " + addr + " | grep -q 'Connected: yes' && echo OK || echo FAIL";
}

std::string bt_disconnect_script(const std::string &addr) {
    if (!valid_bt_addr(addr)) return "echo FAIL";
    return "timeout 10 bluetoothctl disconnect " + addr + " >/dev/null 2>&1 && echo OK || echo FAIL";
}

std::string bt_forget_script(const std::string &addr) {
    if (!valid_bt_addr(addr)) return "echo FAIL";
    return "timeout 10 bluetoothctl remove " + addr + " >/dev/null 2>&1 && echo OK || echo FAIL";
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
