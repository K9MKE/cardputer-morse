// SPDX-License-Identifier: GPL-3.0-or-later
#include "settings.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <sys/stat.h>

namespace morse {

const char *to_string(KeyerMode m) {
    switch (m) {
        case KeyerMode::IambicA: return "Iambic A";
        case KeyerMode::IambicB: return "Iambic B";
        case KeyerMode::Ultimatic: return "Ultimatic";
        case KeyerMode::Straight: return "Straight key";
    }
    return "?";
}

const char *to_string(SpacingStyle s) {
    return s == SpacingStyle::Farnsworth ? "Farnsworth" : "Wordsworth";
}

const char *to_string(SpeechStyle s) {
    switch (s) {
        case SpeechStyle::Off: return "Off";
        case SpeechStyle::LetterName: return "Letter name";
        case SpeechStyle::Phonetic: return "Phonetic";
    }
    return "?";
}

const char *key_input_name(int input) { return input == 1 ? "Key cap" : "Grove port"; }

void key_input_lines(int input, int &dit, int &dah) {
    if (input == 1) {
        dit = 26;
        dah = 23;
    } else {
        dit = 14;
        dah = 15;
    }
}

const char *keyboard_keying_name(int mode) {
    switch (mode) {
        case 1: return "Paddle: Q and P";
        case 2: return "Paddle: A and L";
        case 3: return "Straight: Space";
        default: return "Off";
    }
}

TimingParams Settings::timing_params() const {
    TimingParams p;
    p.char_wpm = char_wpm;
    p.effective_wpm = std::min(effective_wpm, char_wpm);
    p.style = spacing;
    p.weight = weight_tenths / 10.0;
    p.extra_char_gap_ms = extra_char_gap_ms;
    p.extra_word_gap_ms = extra_word_gap_ms;
    return p;
}

KeyerParams Settings::keyer_params() const {
    const Timing t = compute_timing(timing_params());
    KeyerParams k;
    k.mode = keyer;
    k.dit_ms = t.dit_ms;
    k.dah_ms = t.dah_ms;
    k.swap_paddles = swap_paddles;
    k.memory = paddle_memory;
    return k;
}

void Settings::sanitize() {
    char_wpm = std::clamp(char_wpm, 5, 60);
    effective_wpm = std::clamp(effective_wpm, 3, char_wpm);
    extra_char_gap_ms = std::clamp(extra_char_gap_ms, 0, 2000);
    extra_word_gap_ms = std::clamp(extra_word_gap_ms, 0, 5000);
    weight_tenths = std::clamp(weight_tenths, 25, 45);
    tone_hz = std::clamp(tone_hz, 300, 1200);
    rise_ms = std::clamp(rise_ms, 2, 10);
    volume = std::clamp(volume, 0, 100);
    answer_timeout_s = std::clamp(answer_timeout_s, 0, 10);
    repeat_on_miss = std::clamp(repeat_on_miss, 0, 3);
    intro_repeats = std::clamp(intro_repeats, 1, 10);
    decode_channel = std::clamp(decode_channel, 0, 2);
    // Station details: upper case, letters, digits and / only.
    for (std::string *str : {&my_call, &my_name, &my_state}) {
        std::string clean;
        for (char c : *str) {
            if (std::isalnum(static_cast<unsigned char>(c)) || c == '/') clean += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        *str = clean.substr(0, 12);
    }
    {
        std::string clean;
        for (char c : bt_addr) {
            if (std::isxdigit(static_cast<unsigned char>(c)) || c == ':') clean += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        bt_addr = clean.size() == 17 ? clean : "";
    }
    decode_squelch_db = std::clamp(decode_squelch_db, 0, 20);
    audio_buffer_ms = std::clamp(audio_buffer_ms, 0, 200);
    intro_pause_tenths = std::clamp(intro_pause_tenths, 5, 80);
    koch_pass_percent = std::clamp(koch_pass_percent, 70, 100);
    koch_lesson = std::clamp(koch_lesson, 2, 60);
    keyboard_keying = std::clamp(keyboard_keying, 0, 3);
    key_input = std::clamp(key_input, 0, 1);
}

std::string Settings::to_json() const {
    std::ostringstream o;
    o << "{\n"
      << "  \"char_wpm\": " << char_wpm << ",\n"
      << "  \"effective_wpm\": " << effective_wpm << ",\n"
      << "  \"spacing\": " << static_cast<int>(spacing) << ",\n"
      << "  \"extra_char_gap_ms\": " << extra_char_gap_ms << ",\n"
      << "  \"extra_word_gap_ms\": " << extra_word_gap_ms << ",\n"
      << "  \"weight_tenths\": " << weight_tenths << ",\n"
      << "  \"tone_hz\": " << tone_hz << ",\n"
      << "  \"rise_ms\": " << rise_ms << ",\n"
      << "  \"volume\": " << volume << ",\n"
      << "  \"muted\": " << (muted ? 1 : 0) << ",\n"
      << "  \"sidetone\": " << (sidetone ? 1 : 0) << ",\n"
      << "  \"keyer\": " << static_cast<int>(keyer) << ",\n"
      << "  \"swap_paddles\": " << (swap_paddles ? 1 : 0) << ",\n"
      << "  \"paddle_memory\": " << (paddle_memory ? 1 : 0) << ",\n"
      << "  \"keyboard_keying\": " << keyboard_keying << ",\n"
      << "  \"key_input\": " << key_input << ",\n"
      << "  \"debug_logging\": " << (debug_logging ? 1 : 0) << ",\n"
      << "  \"answer_timeout_s\": " << answer_timeout_s << ",\n"
      << "  \"repeat_on_miss\": " << repeat_on_miss << ",\n"
      << "  \"koch_pass_percent\": " << koch_pass_percent << ",\n"
      << "  \"koch_lesson\": " << koch_lesson << ",\n"
      << "  \"show_character\": " << (show_character ? 1 : 0) << ",\n"
      << "  \"intro_repeats\": " << intro_repeats << ",\n"
      << "  \"intro_pause_tenths\": " << intro_pause_tenths << ",\n"
      << "  \"focus_review\": " << (focus_review ? 1 : 0) << ",\n"
      << "  \"decode_channel\": " << decode_channel << ",\n"
      << "  \"exchanges\": " << exchanges << ",\n"
      << "  \"my_call\": \"" << my_call << "\",\n"
      << "  \"my_name\": \"" << my_name << "\",\n"
      << "  \"my_state\": \"" << my_state << "\",\n"
      << "  \"bt_addr\": \"" << bt_addr << "\",\n"
      << "  \"decode_squelch_db\": " << decode_squelch_db << ",\n"
      << "  \"audio_buffer_ms\": " << audio_buffer_ms << ",\n"
      << "  \"decode_log\": " << (decode_log ? 1 : 0) << ",\n"
      << "  \"speech\": " << static_cast<int>(speech) << "\n"
      << "}\n";
    return o.str();
}

namespace {

// Minimal reader for a flat JSON object of numbers, booleans and simple
// strings (no escapes; settings strings are callsigns and names).
std::map<std::string, int> parse_flat(const std::string &s, std::map<std::string, std::string> *strs = nullptr) {
    std::map<std::string, int> m;
    size_t i = 0;
    while (true) {
        size_t k0 = s.find('"', i);
        if (k0 == std::string::npos) break;
        size_t k1 = s.find('"', k0 + 1);
        if (k1 == std::string::npos) break;
        std::string key = s.substr(k0 + 1, k1 - k0 - 1);
        size_t colon = s.find(':', k1);
        if (colon == std::string::npos) break;
        size_t v = colon + 1;
        while (v < s.size() && std::isspace(static_cast<unsigned char>(s[v]))) ++v;
        if (v < s.size() && s[v] == '"') {
            const size_t e = s.find('"', v + 1);
            if (e == std::string::npos) break;
            if (strs) (*strs)[key] = s.substr(v + 1, e - v - 1);
            i = e + 1;
            continue;
        }
        if (s.compare(v, 4, "true") == 0) {
            m[key] = 1;
        } else if (s.compare(v, 5, "false") == 0) {
            m[key] = 0;
        } else {
            char *end = nullptr;
            long n = std::strtol(s.c_str() + v, &end, 10);
            if (end != s.c_str() + v) m[key] = static_cast<int>(n);
        }
        i = v;
    }
    return m;
}

}  // namespace

bool Settings::from_json(const std::string &json) {
    std::map<std::string, std::string> strs;
    auto m = parse_flat(json, &strs);
    auto gets = [&](const char *k, std::string &dst) {
        auto it = strs.find(k);
        if (it != strs.end()) dst = it->second;
    };
    gets("my_call", my_call);
    gets("my_name", my_name);
    gets("my_state", my_state);
    gets("bt_addr", bt_addr);
    if (m.empty()) return false;
    auto get = [&](const char *k, int &dst) {
        auto it = m.find(k);
        if (it != m.end()) dst = it->second;
    };
    auto getb = [&](const char *k, bool &dst) {
        auto it = m.find(k);
        if (it != m.end()) dst = it->second != 0;
    };
    int spacing_i = static_cast<int>(spacing), keyer_i = static_cast<int>(keyer),
        speech_i = static_cast<int>(speech);
    get("char_wpm", char_wpm);
    get("effective_wpm", effective_wpm);
    get("spacing", spacing_i);
    get("extra_char_gap_ms", extra_char_gap_ms);
    get("extra_word_gap_ms", extra_word_gap_ms);
    get("weight_tenths", weight_tenths);
    get("tone_hz", tone_hz);
    get("rise_ms", rise_ms);
    get("volume", volume);
    getb("muted", muted);
    getb("sidetone", sidetone);
    get("keyer", keyer_i);
    getb("swap_paddles", swap_paddles);
    getb("paddle_memory", paddle_memory);
    get("keyboard_keying", keyboard_keying);
    get("key_input", key_input);
    getb("debug_logging", debug_logging);
    get("answer_timeout_s", answer_timeout_s);
    get("repeat_on_miss", repeat_on_miss);
    get("koch_pass_percent", koch_pass_percent);
    get("koch_lesson", koch_lesson);
    getb("show_character", show_character);
    get("intro_repeats", intro_repeats);
    get("intro_pause_tenths", intro_pause_tenths);
    getb("focus_review", focus_review);
    get("decode_channel", decode_channel);
    get("exchanges", exchanges);
    get("decode_squelch_db", decode_squelch_db);
    get("audio_buffer_ms", audio_buffer_ms);
    getb("decode_log", decode_log);
    get("speech", speech_i);
    spacing = spacing_i == 1 ? SpacingStyle::Wordsworth : SpacingStyle::Farnsworth;
    keyer = static_cast<KeyerMode>(std::clamp(keyer_i, 0, 3));
    speech = static_cast<SpeechStyle>(std::clamp(speech_i, 0, 2));
    sanitize();
    return true;
}

bool Settings::load(const std::string &path) {
    std::ifstream f(path);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    return from_json(ss.str());
}

bool Settings::save(const std::string &path) const {
    // Create parent directories.
    for (size_t p = path.find('/', 1); p != std::string::npos; p = path.find('/', p + 1)) {
        mkdir(path.substr(0, p).c_str(), 0755);
    }
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp);
        if (!f) return false;
        f << to_json();
        if (!f) return false;
    }
    return std::rename(tmp.c_str(), path.c_str()) == 0;
}

std::string Settings::default_path() {
    const char *xdg = std::getenv("XDG_CONFIG_HOME");
    std::string base;
    if (xdg && *xdg) {
        base = xdg;
    } else {
        const char *home = std::getenv("HOME");
        base = std::string(home && *home ? home : "/tmp") + "/.config";
    }
    return base + "/cardputer-morse/settings.json";
}

}  // namespace morse
