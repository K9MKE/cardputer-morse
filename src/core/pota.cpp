// SPDX-License-Identifier: GPL-3.0-or-later
#include "pota.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "exchange.h"
#include "json.h"

namespace morse {

namespace {

std::string upper(std::string s) {
    for (auto &c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

// Morse-safe: letters, digits, space, / and - only.
std::string sendable(const std::string &s) {
    std::string out;
    for (char c : upper(s)) {
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '/' || c == '-') out += c;
    }
    return out;
}

std::string clean_field(std::string s) {
    for (auto &c : s) {
        if (c == '|' || c == '\n' || c == '\r') c = ' ';
    }
    return s;
}

int rnd(std::mt19937 &rng, int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); }

template <typename T>
const T &pick(const std::vector<T> &v, std::mt19937 &rng) {
    return v[std::uniform_int_distribution<size_t>(0, v.size() - 1)(rng)];
}

// "US-CA" -> "CA"; "US-CA,US-NV" -> "CA"; "CA-ON" -> "ON".
std::string state_of(const std::string &loc) {
    const std::string first = loc.substr(0, loc.find(','));
    const size_t dash = first.find('-');
    if (dash == std::string::npos) return "";
    const std::string country = first.substr(0, dash), st = first.substr(dash + 1);
    if ((country == "US" || country == "CA") && st.size() == 2) return st;
    return "";
}

}  // namespace

std::vector<Activator> parse_pota_spots(const std::string &text) {
    std::vector<Activator> cw, other;
    Json root;
    if (!parse_json(text, root) || root.type != Json::Arr) return cw;
    for (const auto &e : root.arr) {
        Activator a;
        a.call = sendable(e["activator"].str);
        a.ref = sendable(e["reference"].str);
        a.park = clean_field(e["name"].str.empty() ? e["parkName"].str : e["name"].str);
        a.state = state_of(e["locationDesc"].str);
        if (a.call.size() < 3 || a.ref.empty()) continue;
        (upper(e["mode"].str) == "CW" ? cw : other).push_back(a);
    }
    cw.insert(cw.end(), other.begin(), other.end());
    return cw;
}

std::string ActivatorStore::default_path() {
    if (const char *d = std::getenv("CM_CACHE_DIR"); d && *d) return std::string(d) + "/pota_activators.txt";
    const char *home = std::getenv("HOME");
    return std::string(home ? home : ".") + "/.cache/cardputer-morse/pota_activators.txt";
}

void ActivatorStore::load() {
    list_.clear();
    std::ifstream in(path_);
    std::string line;
    while (std::getline(in, line)) {
        std::vector<std::string> f;
        std::stringstream ss(line);
        std::string part;
        while (std::getline(ss, part, '|')) f.push_back(part);
        if (f.size() < 5 || f[0].empty() || f[1].empty()) continue;
        list_.push_back({f[0], f[1], f[2], f[3], std::max(1, std::atoi(f[4].c_str()))});
    }
}

bool ActivatorStore::save() const {
    const size_t slash = path_.rfind('/');
    if (slash != std::string::npos) {
        std::string dir = path_.substr(0, slash);
        std::string cmd = "mkdir -p '" + dir + "'";
        if (dir.find('\'') == std::string::npos && std::system(cmd.c_str()) != 0) return false;
    }
    std::ofstream out(path_);
    for (const auto &a : list_) out << a.call << '|' << a.ref << '|' << a.park << '|' << a.state << '|' << a.seen << '\n';
    return static_cast<bool>(out);
}

void ActivatorStore::merge(const std::vector<Activator> &spots) {
    for (const auto &s : spots) {
        auto it = std::find_if(list_.begin(), list_.end(),
                               [&](const Activator &a) { return a.call == s.call && a.ref == s.ref; });
        if (it != list_.end()) {
            ++it->seen;
        } else {
            list_.push_back(s);
        }
    }
    std::stable_sort(list_.begin(), list_.end(), [](const Activator &a, const Activator &b) { return a.seen > b.seen; });
    if (list_.size() > 500) list_.resize(500);
}

void ActivatorStore::add_missing(const std::vector<Activator> &more) {
    for (const auto &s : more) {
        if (list_.size() >= 500) break;
        const bool known = std::any_of(list_.begin(), list_.end(),
                                       [&](const Activator &a) { return a.call == s.call && a.ref == s.ref; });
        if (!known) list_.push_back(s);
    }
}

Activator random_activator(std::mt19937 &rng) {
    Activator a;
    a.call = random_us_call(rng);
    a.ref = "US-" + std::to_string(rnd(rng, 1, 9999));
    while (a.ref.size() < 7) a.ref.insert(3, "0");
    a.state = random_state(rng);
    a.park = "a park in " + a.state;
    return a;
}

std::vector<QsoLine> make_pota_run(const Activator &act, std::mt19937 &rng) {
    std::vector<QsoLine> out;
    const std::string A = act.call;
    const std::string sa = act.state.empty() ? "" : " " + act.state + " " + act.state;
    auto say = [&](int who, const std::string &call, const std::string &text) { out.push_back({who, call, text}); };

    const std::vector<std::string> cqs = {"CQ POTA CQ POTA DE " + A + " " + A + " K",
                                          "CQ POTA DE " + A + " " + A + " " + act.ref + " K",
                                          "CQ CQ POTA DE " + A + " " + A + " K"};
    say(0, A, pick(cqs, rng));
    const int contacts = rnd(rng, 3, 5);
    for (int i = 0; i < contacts; ++i) {
        const std::string H = random_us_call(rng);
        const std::string sh = random_state(rng);
        const int who = i + 1;
        const std::string rst_a = rnd(rng, 0, 4) ? "5NN" : (rnd(rng, 0, 1) ? "579" : "559");
        const std::string rst_h = rnd(rng, 0, 4) ? "5NN" : "579";
        const int style = rnd(rng, 0, 9);
        if (i > 0) {
            // Between contacts the activator just calls again.
            const std::vector<std::string> qrz = {"QRZ POTA DE " + A + " K", "QRZ " + A, "CQ POTA " + A + " K"};
            say(0, A, pick(qrz, rng));
        }
        if (style == 0) {
            // A partial call and a repeat.
            say(who, H, H);
            say(0, A, H.substr(0, std::min<size_t>(3, H.size())) + "? AGN");
            say(who, H, H + " " + H);
            say(0, A, H + " UR " + rst_a + " " + rst_a + sa + " BK");
            say(who, H, "BK R TU UR " + rst_h + " " + sh + " " + sh + " 73 BK");
            say(0, A, "TU 73 EE");
        } else if (style == 1) {
            // Park to park.
            Activator other = random_activator(rng);
            say(who, H, H + " P2P");
            say(0, A, H + " UR " + rst_a + sa + " BK");
            say(who, H, "BK TU " + rst_h + " " + sh + " " + sh + " P2P " + other.ref + " " + other.ref + " BK");
            say(0, A, "TU P2P 73 EE");
        } else if (style < 6) {
            say(who, H, H);
            const std::vector<std::string> rep = {H + " GM UR " + rst_a + " " + rst_a + sa + " BK",
                                                  H + " TU UR " + rst_a + sa + " BK",
                                                  H + " GA UR " + rst_a + " " + rst_a + sa + " BK"};
            say(0, A, pick(rep, rng));
            const std::vector<std::string> back = {"BK TU UR " + rst_h + " " + rst_h + " " + sh + " " + sh + " 73 BK",
                                                   "R TU " + rst_h + " " + sh + " 73 EE",
                                                   "BK TU " + rst_h + " " + sh + " " + sh + " TNX PARK 73 BK"};
            say(who, H, pick(back, rng));
            const std::vector<std::string> end = {"TU 73 EE", "TU 72 EE", "R TU 73"};
            say(0, A, pick(end, rng));
        } else {
            // Short, contest-style.
            say(who, H, H + " " + H);
            say(0, A, H + " " + rst_a + sa);
            say(who, H, "TU " + rst_h + " " + sh);
            say(0, A, "TU EE");
        }
    }
    say(0, A, "QRT TNX ALL 73 DE " + A + " SK");
    return out;
}

}  // namespace morse
