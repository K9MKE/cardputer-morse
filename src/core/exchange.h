// SPDX-License-Identifier: GPL-3.0-or-later
// On-air exchanges for practice: POTA, SOTA, Field Day, CWT, SST, NAQP,
// CQ WW, Sweepstakes and the ARRL DX contest. Each makes a random station
// and the text it sends, and checks what you copied.
#pragma once

#include <random>
#include <string>
#include <vector>

namespace morse {

struct ExchangeType {
    const char *id;
    const char *name;
    const char *cq;      // their call for contacts: {CALL}
    const char *reply;   // their exchange after you call: {MYCALL} and fields
    const char *fields;  // what you copy, space separated: CALL RST ST ...
    const char *mine;    // your exchange back: {CALL} {MYNAME} {MYST} ...
};

// All types, in Settings order (bit i of Settings::exchanges).
const std::vector<ExchangeType> &exchange_types();

struct Station {
    std::string call;
    std::vector<std::pair<std::string, std::string>> fields;  // name, value as sent
    std::string get(const std::string &name) const;
};

struct MyStation {
    std::string call = "N0CALL", name = "OP", state = "IL";
};

// A random station for `type`.
Station make_station(const ExchangeType &type, std::mt19937 &rng);
// Fill a template ({CALL}, {MYCALL}, {RST}, ...) for this station.
std::string fill(const std::string &tmpl, const Station &st, const MyStation &me);

// Check copied text against the fields, in order. Accepts 599 for 5NN and
// cut numbers (T for 0, N for 9) in numbers. One flag per field.
std::vector<bool> check_copy(const ExchangeType &type, const Station &st, const std::string &typed);

// Random pieces, for other practice that needs them.
std::string random_us_call(std::mt19937 &rng);
std::string random_state(std::mt19937 &rng);
std::string random_dx_call(std::mt19937 &rng);

// Words that match, for sent text against what was expected (both in any
// case): number right out of total.
int count_matching_words(const std::string &expected, const std::string &sent, int *total);

}  // namespace morse
