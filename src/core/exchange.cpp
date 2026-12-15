// SPDX-License-Identifier: GPL-3.0-or-later
#include "exchange.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace morse {

const std::vector<ExchangeType> &exchange_types() {
    static const std::vector<ExchangeType> t = {
        {"pota", "POTA (parks)", "CQ POTA DE {CALL} {CALL} K", "{MYCALL} TU UR {RST} {ST} {ST} BK", "CALL RST ST",
         "TU UR 5NN {MYST} {MYST} 73"},
        {"sota", "SOTA (summits)", "CQ SOTA DE {CALL}/P {CALL}/P K", "{MYCALL} UR {RST} {RST} REF {SUMMIT} BK",
         "CALL RST SUMMIT", "TU 5NN 5NN {MYST} 73"},
        {"fd", "Field Day", "CQ FD {CALL} {CALL}", "{MYCALL} {CLASS} {SEC}", "CALL CLASS SEC", "TU 1D {MYST}"},
        {"cwt", "CWops CWT", "CQ CWT {CALL}", "{MYCALL} {NAME} {NR}", "CALL NAME NR", "{MYNAME} {MYST}"},
        {"sst", "K1USN SST", "CQ SST {CALL}", "{MYCALL} {NAME} {ST}", "CALL NAME ST", "{MYNAME} {MYST}"},
        {"naqp", "NA QSO Party", "CQ NA {CALL}", "{MYCALL} {NAME} {ST}", "CALL NAME ST", "{MYNAME} {MYST}"},
        {"cqww", "CQ WW DX", "CQ TEST {CALL}", "{MYCALL} {RST} {ZONE}", "CALL RST ZONE", "5NN 4"},
        {"ss", "Sweepstakes", "CQ SS {CALL}", "{MYCALL} {NR} {PREC} {CALL} {CK} {SEC}", "CALL NR PREC CK SEC",
         "1 A {MYCALL} 99 {MYST}"},
        {"arrldx", "ARRL DX", "CQ TEST {CALL}", "{MYCALL} {RST} {PWR}", "CALL RST PWR", "5NN {MYST}"},
    };
    return t;
}

namespace {

const char *kStates[] = {"AL", "AK", "AZ", "AR", "CA", "CO", "CT", "DE", "FL", "GA", "HI", "ID", "IL", "IN", "IA",
                         "KS", "KY", "LA", "ME", "MD", "MA", "MI", "MN", "MS", "MO", "MT", "NE", "NV", "NH", "NJ",
                         "NM", "NY", "NC", "ND", "OH", "OK", "OR", "PA", "RI", "SC", "SD", "TN", "TX", "UT", "VT",
                         "VA", "WA", "WV", "WI", "WY"};
const char *kSections[] = {"CT",  "EMA", "ME",  "NH",  "RI",  "VT",  "WMA", "ENY", "NLI", "NNJ", "NNY", "SNJ",
                           "WNY", "DE",  "EPA", "MDC", "WPA", "AL",  "GA",  "KY",  "NC",  "NFL", "SC",  "SFL",
                           "WCF", "TN",  "VA",  "AR",  "LA",  "MS",  "NM",  "NTX", "OK",  "STX", "WTX", "EB",
                           "LAX", "ORG", "SB",  "SCV", "SDG", "SF",  "SJV", "SV",  "AZ",  "EWA", "ID",  "MT",
                           "NV",  "OR",  "UT",  "WWA", "WY",  "MI",  "OH",  "WV",  "IL",  "IN",  "WI",  "CO",
                           "IA",  "KS",  "MN",  "MO",  "NE",  "ND",  "SD",  "ONE", "ONS", "QC",  "BC"};
const char *kNames[] = {"BOB", "JIM",  "TOM", "JOE", "DAVE", "MIKE", "JOHN", "BILL", "STEVE", "DAN",
                        "AL",  "ED",   "RON", "KEN", "GARY", "ANN",  "SUE",  "PAT",  "KIM",   "LIZ",
                        "RICK", "PETE", "RAY", "ROB", "TED",  "SAM",  "BEN",  "NED",  "HAL",   "MAX"};
const char *kSummitAssoc[] = {"W7W/LC", "W6/CT", "W4C/CM", "W0C/FR", "W1/HA", "W2/GC", "W7A/CN", "VE2/LR",
                              "G/LD",   "GW/NW", "DL/AL",  "HB/BE",  "OE/TI", "W5N/PW", "W8V/SR"};
const char *kDxPrefixes[] = {"G", "M0", "DL", "F", "I", "EA", "ON", "PA", "OH", "SM", "LA", "OK", "SP", "HA",
                             "JA", "VK", "ZL", "LU", "PY", "CE", "XE", "KP4", "VE3", "VE7", "EI", "GM", "YO", "LZ"};

template <size_t N>
const char *pick(const char *(&arr)[N], std::mt19937 &rng) {
    return arr[std::uniform_int_distribution<size_t>(0, N - 1)(rng)];
}

int rnd(std::mt19937 &rng, int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(rng); }

char letter(std::mt19937 &rng) { return static_cast<char>('A' + rnd(rng, 0, 25)); }

std::string us_call(std::mt19937 &rng) {
    std::string c;
    switch (rnd(rng, 0, 5)) {
        case 0: c = std::string(1, "KWN"[rnd(rng, 0, 2)]); break;                   // 1x3
        case 1: c = std::string(1, "KWN"[rnd(rng, 0, 2)]) + letter(rng); break;     // 2x3
        case 2: c = std::string("A") + static_cast<char>('A' + rnd(rng, 0, 11)); break;  // AA-AL
        default: c = std::string(1, "KWN"[rnd(rng, 0, 2)]); break;
    }
    c += static_cast<char>('0' + rnd(rng, 0, 9));
    const int n = c.size() == 2 && rnd(rng, 0, 2) == 0 ? 2 : 3;
    for (int i = 0; i < n; ++i) c += letter(rng);
    return c;
}

std::string dx_call(std::mt19937 &rng) {
    std::string c = pick(kDxPrefixes, rng);
    if (!std::isdigit(static_cast<unsigned char>(c.back()))) c += static_cast<char>('0' + rnd(rng, 1, 9));
    const int n = rnd(rng, 2, 3);
    for (int i = 0; i < n; ++i) c += letter(rng);
    return c;
}

std::string upper(std::string s) {
    for (auto &c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

std::vector<std::string> words(const std::string &s) {
    std::vector<std::string> out;
    std::stringstream ss(upper(s));
    std::string w;
    while (ss >> w) out.push_back(w);
    return out;
}

// Normalise numbers sent with cut digits: 5NN -> 599, T -> 0, N -> 9.
std::string normal(const std::string &field, std::string v) {
    v = upper(v);
    const bool numeric = field == "RST" || field == "NR" || field == "ZONE" || field == "CK" || field == "PWR";
    if (numeric) {
        for (auto &c : v) {
            if (c == 'N') c = '9';
            if (c == 'T' || c == 'O') c = '0';
        }
        if (field != "PWR") {
            // Leading zeros do not matter: 004 = 4.
            size_t i = 0;
            while (i + 1 < v.size() && v[i] == '0') ++i;
            v = v.substr(i);
        }
    }
    if (field == "PWR" && (v == "1K" || v == "K")) v = "KW";
    return v;
}

}  // namespace

std::string random_us_call(std::mt19937 &rng) { return us_call(rng); }
std::string random_state(std::mt19937 &rng) { return pick(kStates, rng); }
std::string random_dx_call(std::mt19937 &rng) { return dx_call(rng); }

std::string Station::get(const std::string &name) const {
    if (name == "CALL") return call;
    for (const auto &[k, v] : fields) {
        if (k == name) return v;
    }
    return "";
}

Station make_station(const ExchangeType &type, std::mt19937 &rng) {
    Station st;
    const std::string id = type.id;
    st.call = (id == "cqww" && rnd(rng, 0, 2)) || id == "arrldx" ? dx_call(rng) : us_call(rng);
    if (id == "sota" && rnd(rng, 0, 3) == 0) st.call = dx_call(rng);
    st.fields.push_back({"RST", rnd(rng, 0, 4) ? "5NN" : (rnd(rng, 0, 1) ? "579" : "559")});
    st.fields.push_back({"ST", pick(kStates, rng)});
    st.fields.push_back({"NAME", pick(kNames, rng)});
    st.fields.push_back({"SEC", pick(kSections, rng)});
    st.fields.push_back({"CLASS", std::to_string(rnd(rng, 1, 4)) + "ABDEF"[rnd(rng, 0, 4)]});
    st.fields.push_back({"NR", std::to_string(id == "cwt" ? rnd(rng, 1, 3999) : rnd(rng, 1, 600))});
    st.fields.push_back({"PREC", std::string(1, "ABQMSU"[rnd(rng, 0, 5)])});
    char ck[4];
    std::snprintf(ck, sizeof(ck), "%02d", rnd(rng, 0, 99));
    st.fields.push_back({"CK", ck});
    st.fields.push_back({"ZONE", std::to_string(rnd(rng, 1, 40))});
    const char *pwr[] = {"100", "KW", "500", "5", "400"};
    st.fields.push_back({"PWR", pick(pwr, rng)});
    char summit[24];
    std::snprintf(summit, sizeof(summit), "%s-%03d", pick(kSummitAssoc, rng), rnd(rng, 1, 199));
    st.fields.push_back({"SUMMIT", summit});
    return st;
}

std::string fill(const std::string &tmpl, const Station &st, const MyStation &me) {
    std::string out;
    for (size_t i = 0; i < tmpl.size(); ++i) {
        if (tmpl[i] != '{') {
            out += tmpl[i];
            continue;
        }
        const size_t e = tmpl.find('}', i);
        if (e == std::string::npos) break;
        const std::string key = tmpl.substr(i + 1, e - i - 1);
        if (key == "MYCALL") {
            out += me.call;
        } else if (key == "MYNAME") {
            out += me.name;
        } else if (key == "MYST") {
            out += me.state;
        } else {
            out += st.get(key);
        }
        i = e;
    }
    return out;
}

std::vector<bool> check_copy(const ExchangeType &type, const Station &st, const std::string &typed) {
    const auto names = words(type.fields);
    auto got = words(typed);
    std::vector<bool> ok(names.size(), false);
    for (size_t i = 0; i < names.size() && i < got.size(); ++i) {
        std::string want = st.get(names[i]);
        // The CQ of a SOTA activator carries /P; either way is right.
        std::string g = got[i];
        if (names[i] == "CALL") {
            const size_t slash = g.find("/P");
            if (slash != std::string::npos && slash + 2 == g.size()) g = g.substr(0, slash);
        }
        ok[i] = normal(names[i], g) == normal(names[i], want);
    }
    return ok;
}

int count_matching_words(const std::string &expected, const std::string &sent, int *total) {
    const auto e = words(expected), s = words(sent);
    if (total) *total = static_cast<int>(e.size());
    int n = 0;
    std::vector<bool> used(s.size(), false);
    for (const auto &w : e) {
        for (size_t j = 0; j < s.size(); ++j) {
            if (!used[j] && normal("RST", s[j]) == normal("RST", w)) {
                used[j] = true;
                ++n;
                break;
            }
        }
    }
    return n;
}

}  // namespace morse
