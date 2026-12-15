// SPDX-License-Identifier: GPL-3.0-or-later
#include "qso_sim.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>

namespace morse {

namespace {

const char *kNames[] = {"BOB",  "JIM",  "TOM", "JOE",  "DAVE", "MIKE", "JOHN", "BILL", "STEVE", "DAN",
                        "ED",   "RON",  "KEN", "GARY", "ANN",  "SUE",  "PAT",  "KIM",  "LIZ",   "RICK",
                        "PETE", "RAY",  "ROB", "TED",  "SAM",  "BEN",  "HAL",  "MAX",  "CARL",  "FRED"};
struct City {
    const char *city, *state;
};
const City kCities[] = {{"DENVER", "CO"},   {"AUSTIN", "TX"},   {"BOISE", "ID"},    {"TULSA", "OK"},
                        {"OMAHA", "NE"},    {"ITHACA", "NY"},    {"SALEM", "OR"},    {"MESA", "AZ"},
                        {"TAMPA", "FL"},    {"DAYTON", "OH"},   {"FARGO", "ND"},    {"RENO", "NV"},
                        {"MACON", "GA"},    {"ERIE", "PA"},     {"BANGOR", "ME"},   {"NASHUA", "NH"},
                        {"ALBANY", "NY"},   {"MOBILE", "AL"},   {"BUTTE", "MT"},    {"PROVO", "UT"},
                        {"TACOMA", "WA"},   {"DULUTH", "MN"},   {"MADISON", "WI"},  {"LANSING", "MI"},
                        {"KNOXVILLE", "TN"}, {"RALEIGH", "NC"}, {"WICHITA", "KS"},  {"AMES", "IA"},
                        {"FRESNO", "CA"},   {"LAREDO", "TX"},   {"HILO", "HI"},     {"JUNEAU", "AK"}};
const char *kRigs[] = {"IC7300", "K3", "FT991A", "TS590", "KX2", "K4", "FTDX10", "IC705", "KX3", "HOMEBREW"};
const char *kAnts[] = {"DIPOLE", "VERT", "YAGI", "EFHW", "LOOP", "G5RV", "HEXBEAM", "WIRE"};
const char *kPwr[] = {"100", "5", "50", "500", "10", "100"};
struct Weather {
    const char *wx;
    int lo, hi;
};
const Weather kWx[] = {{"SUNNY", 50, 85}, {"CLDY", 35, 70}, {"RAIN", 40, 65}, {"SNOW", 10, 30},
                       {"CLEAR", 20, 80}, {"WINDY", 30, 60}, {"FOGGY", 40, 55}};

template <size_t N>
const char *pick(const char *(&arr)[N], std::mt19937 &rng) {
    return arr[std::uniform_int_distribution<size_t>(0, N - 1)(rng)];
}
int rnd(std::mt19937 &rng, int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); }

std::vector<std::string> upper_words(const std::string &s) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string w;
    while (ss >> w) {
        for (auto &c : w) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        out.push_back(w);
    }
    return out;
}

// Words that end a name, QTH or rig.
const std::set<std::string> &stop_words() {
    static const std::set<std::string> s = {
        "HW",  "HW?", "BK",  "K",    "KN",  "<KN>", "<BT>", "<AR>", "<SK>", "AR",  "SK",  "=",   "ES",
        "UR",  "RST", "NAME", "OP",  "QTH", "RIG",  "ANT",  "PWR",  "WX",   "DE",  "TNX", "TU",  "73",
        "SO",  "OK",  "R",   "FB",   "NR",  "AGN",  "?",    "BTU",  "CPY",  "CPY?", "HR", "IS",  "TEMP",
        "AGE", "<AS>", "GM", "GA",   "GE",  "QSO",  "FER",  "AND",  "+"};
    return s;
}

bool is_filler(const std::string &w) { return w == "HR" || w == "IS" || w == "NR" || w == "=" || w == "HERE"; }

// Up to `max` words after the keyword at i, stopping at a stop word or when
// the value starts to repeat (CHICAGO IL CHICAGO IL).
std::string value_after(const std::vector<std::string> &w, size_t i, size_t max, std::set<size_t> *used) {
    size_t j = i + 1;
    while (j < w.size() && is_filler(w[j])) ++j;
    std::vector<std::string> v;
    for (; j < w.size() && v.size() < max; ++j) {
        if (stop_words().count(w[j])) break;
        if (!v.empty() && w[j] == v.front()) break;
        v.push_back(w[j]);
        if (used) used->insert(j);
    }
    std::string out;
    for (const auto &x : v) out += (out.empty() ? "" : " ") + x;
    return out;
}

bool is_rst(const std::string &w) {
    if (w.size() != 3) return false;
    if (w[0] < '1' || w[0] > '5') return false;
    for (int i = 1; i < 3; ++i) {
        const char c = w[i];
        if (!((c >= '1' && c <= '9') || c == 'N')) return false;
    }
    return true;
}

std::string rst_digits(std::string w) {
    for (auto &c : w) {
        if (c == 'N') c = '9';
    }
    return w;
}

}  // namespace

bool looks_like_call(const std::string &word) {
    // Keep the longest part of PREFIX/CALL/SUFFIX.
    std::string best;
    std::stringstream ss(word);
    std::string part;
    while (std::getline(ss, part, '/')) {
        if (part.size() > best.size()) best = part;
    }
    if (best.size() < 3 || best.size() > 7) return false;
    int digits = 0;
    size_t last_digit = std::string::npos;
    for (size_t i = 0; i < best.size(); ++i) {
        const char c = best[i];
        if (std::isdigit(static_cast<unsigned char>(c))) {
            ++digits;
            last_digit = i;
        } else if (!std::isupper(static_cast<unsigned char>(c))) {
            return false;
        }
    }
    if (digits == 0 || digits > 2 || last_digit == best.size() - 1) return false;
    for (size_t i = 0; i < last_digit; ++i) {
        if (std::isupper(static_cast<unsigned char>(best[i]))) return true;
    }
    return false;
}

HeardOver parse_over(const std::string &text) {
    HeardOver h;
    const auto w = upper_words(text);
    std::set<size_t> used;
    auto ask_word = [](const std::string &x) { return x == "NAME" || x == "OP" || x == "QTH" || x == "RST"; };
    for (size_t i = 0; i < w.size(); ++i) {
        const std::string &x = w[i];
        if (x == "CQ") h.cq = true;
        if (x == "QRS" || x == "QRS?") h.qrs = true;
        if (x == "QRQ" || x == "QRQ?") h.qrq = true;
        if (x == "QRL?" || x == "QRL") h.qrl = true;
        // NAME? QTH? RST? (or NAME ?) ask for that again.
        std::string base = x;
        if (base.size() > 1 && base.back() == '?') base.pop_back();
        const bool ask = (x != base && ask_word(base)) || (x == "?" && i > 0 && ask_word(w[i - 1]));
        if (ask) {
            const std::string what = x == "?" ? w[i - 1] : base;
            const std::string a = what == "OP" ? "NAME" : what;
            if (std::find(h.asks.begin(), h.asks.end(), a) == h.asks.end()) h.asks.push_back(a);
            if (x != "?") used.insert(i);
            continue;
        }
        if (x == "AGN" || x == "AGN?" || x == "?" || x == "QRZ?" || x == "RPT" || x == "QRZ") h.again = true;
        if (x == "DE") {
            if (i > 0 && looks_like_call(w[i - 1])) h.to_call = w[i - 1];
            if (i + 1 < w.size() && looks_like_call(w[i + 1])) h.de_call = w[i + 1];
        }
        if (x == "73" || x == "<SK>" || x == "SK" || x == "CUL" || x == "GB" || x == "QRT" || x == "<VA>") h.closing = true;
        if ((x == "NAME" || x == "OP") && h.name.empty()) h.name = value_after(w, i, 1, &used);
        if (x == "QTH" && h.qth.empty()) h.qth = value_after(w, i, 3, &used);
        if (x == "RIG" && h.rig.empty()) h.rig = value_after(w, i, 1, &used);
        if (h.rst.empty() && is_rst(x) && (i == 0 || w[i - 1] != "RIG")) h.rst = rst_digits(x);
    }
    for (size_t i = 0; i < w.size(); ++i) {
        if (!used.count(i) && looks_like_call(w[i]) &&
            std::find(h.calls.begin(), h.calls.end(), w[i]) == h.calls.end())
            h.calls.push_back(w[i]);
    }
    // TNX FER QSO / TU FER QSO also closes.
    if (text.find("FER QSO") != std::string::npos || text.find("fer qso") != std::string::npos) h.closing = true;
    // "QRZ?" with CQ is a call; on its own it asks who is there.
    if (h.cq) h.again = false;
    return h;
}

QsoSim::QsoSim(MyStation me, unsigned seed, int hour) : me_(std::move(me)), rng_(seed), hour_(hour) { restart(); }

void QsoSim::restart() {
    stage_ = Stage::CallCq;
    p_ = QsoPartner{};
    p_.call = rnd(rng_, 0, 5) ? random_us_call(rng_) : random_dx_call(rng_);
    p_.name = pick(kNames, rng_);
    const City &c = kCities[rnd(rng_, 0, static_cast<int>(sizeof(kCities) / sizeof(kCities[0])) - 1)];
    p_.city = c.city;
    p_.state = c.state;
    const char *rsts[] = {"5NN", "579", "589", "559", "569", "5NN"};
    p_.rst = pick(rsts, rng_);
    p_.rig = pick(kRigs, rng_);
    p_.pwr = pick(kPwr, rng_);
    p_.ant = pick(kAnts, rng_);
    const Weather &wx = kWx[rnd(rng_, 0, static_cast<int>(sizeof(kWx) / sizeof(kWx[0])) - 1)];
    p_.wx = wx.wx;
    p_.temp = std::to_string(rnd(rng_, wx.lo, wx.hi));
    switch (rnd(rng_, 0, 3)) {
        case 0: p_.extra = "AGE HR " + std::to_string(rnd(rng_, 22, 84)); break;
        case 1: p_.extra = "HAM SINCE " + std::to_string(rnd(rng_, 1962, 2024)); break;
        case 2: p_.extra = "RETIRED " + std::string(rnd(rng_, 0, 1) ? "TEACHER" : "ENGINEER"); break;
        default: p_.extra = "NEW TO CW ES HVG FUN"; break;
    }
    p_.wpm_offset = rnd(rng_, -2, 2);
    p_.hz_offset = rnd(rng_, 0, 1) ? rnd(rng_, 60, 140) : -rnd(rng_, 60, 140);
    last_.clear();
    heard_name_.clear();
    heard_qth_.clear();
    heard_rst_.clear();
    heard_rig_.clear();
    mycall_.clear();
    call_right_ = false;
    asked_name_ = false;
    asked_rst_ = false;
    speed_change_ = 0;
}

std::string QsoSim::start_hint() const { return "Call CQ: CQ CQ DE " + me_.call + " " + me_.call + " K"; }

std::string QsoSim::greeting() const { return hour_ < 12 ? "GM" : hour_ < 18 ? "GA" : "GE"; }

std::string QsoSim::you() const { return heard_name_.empty() ? "OM" : heard_name_; }

QsoSim::Reply QsoSim::on_over(const std::string &sent) {
    const HeardOver h = parse_over(sent);
    const bool empty = upper_words(sent).empty();
    if (stage_ == Stage::Done) return {"", "QSO done. Enter for a new one"};
    if (empty) return {"", ""};
    if (h.qrs) speed_change_ = std::max(speed_change_ - 4, -30);
    if (h.qrq) speed_change_ = std::min(speed_change_ + 4, 20);
    const bool speed_only = (h.qrs || h.qrq) && !h.has_content() && h.asks.empty() && !h.cq;
    if ((h.again || speed_only) && !last_.empty() && h.calls.empty() && !h.has_content() && h.asks.empty()) {
        const std::string pre = h.qrs ? "QRS " : h.qrq ? "QRQ " : "";
        return {pre + last_, h.qrs   ? "They slowed down and sent it again"
                             : h.qrq ? "They sped up and sent it again"
                                     : "They sent it again"};
    }

    if (stage_ == Stage::CallCq) {
        if (h.qrl && !h.cq) return {"", "Nobody answered: the frequency is clear. Now call CQ"};
        if (!h.cq) return {"", "Nobody heard a CQ. " + start_hint()};
        if (h.calls.empty()) return {"", "They need your call. " + start_hint()};
        mycall_ = !h.de_call.empty() ? h.de_call : h.calls.front();
        last_ = mycall_ + " DE " + p_.call + " " + p_.call + (rnd(rng_, 0, 1) ? " K" : " <AR>");
        stage_ = Stage::Answer;
        return {last_, "Answer: their call DE yours, then RST, NAME, QTH and KN" + call_note()};
    }
    if (stage_ == Stage::Answer) {
        // Only calls, no report: you are sending your call again (to put
        // right how they copied it), or calling CQ again.
        const bool names_them = std::find(h.calls.begin(), h.calls.end(), p_.call) != h.calls.end();
        if ((h.cq || (!names_them && !h.has_content() && h.asks.empty())) && !h.calls.empty()) {
            std::string mine = h.de_call;
            if (mine.empty()) {
                for (const auto &c : h.calls) {
                    if (c != p_.call) mine = c;
                }
            }
            if (mine.empty()) mine = mycall_;
            const bool changed = mine != mycall_;
            mycall_ = mine;
            last_ = (changed ? "R R " : "") + mycall_ + " DE " + p_.call + " " + p_.call + " K";
            return {last_, (changed ? "They copied your call again. " : "") +
                               std::string("Answer: their call DE yours, then RST, NAME, QTH and KN") + call_note()};
        }
        return first_over(h);
    }
    if (!h.asks.empty() && !h.has_content()) return answer_asks(h);
    if (stage_ == Stage::Ragchew) return h.closing ? closing_over(h) : second_over(h);
    return closing_over(h);
}

std::string QsoSim::call_note() const {
    if (mycall_.empty() || me_.call == "N0CALL" || mycall_ == me_.call) return "";
    return ". They copied your call as " + mycall_ + ": send DE " + me_.call + " " + me_.call + " to put it right";
}

std::string QsoSim::call_fixes(const HeardOver &h) {
    std::string out;
    // You sent your call again after DE: they take the new copy.
    if (!h.de_call.empty() && h.de_call != mycall_ && h.de_call != p_.call) {
        mycall_ = h.de_call;
        out += " <BT> SRI R UR CALL " + mycall_ + " " + mycall_;
    }
    // You called them by another call: they send theirs again.
    if (!h.to_call.empty() && h.to_call != p_.call) {
        out += " <BT> MY CALL " + p_.call + " " + p_.call;
    } else if (!h.to_call.empty()) {
        call_right_ = true;
    }
    return out;
}

QsoSim::Reply QsoSim::answer_asks(const HeardOver &h) {
    std::string s = mycall_ + " DE " + p_.call + call_fixes(h) + " R R";
    for (const auto &a : h.asks) {
        if (a == "NAME") s += " <BT> NAME " + p_.name + " " + p_.name + " " + p_.name;
        if (a == "QTH") s += " <BT> QTH " + p_.city + " " + p_.state + " " + p_.city + " " + p_.state;
        if (a == "RST") s += " <BT> UR RST " + p_.rst + " " + p_.rst;
    }
    s += " <BT> " + mycall_ + " DE " + p_.call + " KN";
    last_ = s;
    return {s, "They sent it again. Carry on" + call_note()};
}

QsoSim::Reply QsoSim::first_over(const HeardOver &h) {
    call_right_ = std::find(h.calls.begin(), h.calls.end(), p_.call) != h.calls.end();
    heard_name_ = h.name;
    heard_qth_ = h.qth;
    heard_rst_ = h.rst;
    heard_rig_ = h.rig;
    std::string fixes;
    if (!h.de_call.empty() && h.de_call != mycall_ && h.de_call != p_.call) {
        mycall_ = h.de_call;
        fixes = " <BT> R R UR CALL " + mycall_;
    }
    std::string s = mycall_ + " DE " + p_.call + fixes;
    if (!call_right_) s += " <BT> MY CALL " + p_.call + " " + p_.call;
    s += " <BT> R " + greeting() + " " + you() + " TNX FER CALL <BT> UR RST " + p_.rst + " " + p_.rst;
    s += " <BT> NAME " + p_.name + " " + p_.name + " <BT> QTH " + p_.city + " " + p_.state + " " + p_.city + " " +
         p_.state + " <BT> ";
    if (heard_name_.empty()) {
        s += "UR NAME? ";
        asked_name_ = true;
    }
    if (heard_rst_.empty()) {
        s += "MY RST? ";
        asked_rst_ = true;
    }
    if (!heard_qth_.empty() && rnd(rng_, 0, 1)) {
        std::stringstream q(heard_qth_);
        std::string town;
        q >> town;
        s += "FB " + town + " ";
    }
    s += "HW CPY? " + mycall_ + " DE " + p_.call + " KN";
    last_ = s;
    stage_ = Stage::Ragchew;
    return {s, "Your turn: R TNX, then RIG, ANT, WX and HW? KN. Or 73 <SK> to end. NAME? QTH? RST? or AGN? if you missed it" +
                   call_note()};
}

QsoSim::Reply QsoSim::second_over(const HeardOver &h) {
    if (heard_name_.empty() && !h.name.empty()) heard_name_ = h.name;
    if (heard_rst_.empty() && !h.rst.empty()) heard_rst_ = h.rst;
    if (heard_qth_.empty() && !h.qth.empty()) heard_qth_ = h.qth;
    if (heard_rig_.empty()) heard_rig_ = h.rig;
    std::string s = mycall_ + " DE " + p_.call + call_fixes(h) + " R FB " + you();
    if (asked_rst_ && !h.rst.empty()) s += " <BT> R RST " + h.rst;
    if (!h.rig.empty()) s += " <BT> FB ON UR " + h.rig;
    s += " <BT> RIG HR " + p_.rig + " " + p_.pwr + "W ES ANT " + p_.ant;
    s += " <BT> WX " + p_.wx + " TEMP " + p_.temp + "F <BT> " + p_.extra + " <BT> HW? " + mycall_ + " DE " + p_.call +
         " KN";
    last_ = s;
    stage_ = Stage::Close;
    return {s, "Wrap up: TNX FER QSO, 73 and <SK>" + call_note()};
}

QsoSim::Reply QsoSim::closing_over(const HeardOver &h) {
    if (heard_name_.empty() && !h.name.empty()) heard_name_ = h.name;
    std::string s = mycall_ + " DE " + p_.call + call_fixes(h) + " R";
    if (h.closing) {
        s += " TNX FER FB QSO " + you() + " ES HPE CUL <BT> 73 73 <SK> " + mycall_ + " DE " + p_.call + " TU EE";
    } else {
        s += " FB " + you() + " <BT> SRI MUST QRT FER DINNER <BT> TNX FER QSO 73 <SK> " + mycall_ + " DE " + p_.call +
             " EE";
    }
    last_ = s;
    stage_ = Stage::Done;
    return {s, "QSO done. Enter for a new one"};
}

}  // namespace morse
