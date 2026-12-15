// SPDX-License-Identifier: GPL-3.0-or-later
// Koch method character orders.
#pragma once

#include <string>
#include <vector>

namespace morse {

struct KochOrder {
    const char *name;
    std::vector<std::string> chars;
};

// LCWO order (Learn CW Online, lcwo.net): 41 characters.
const KochOrder &koch_lcwo();

// The first `lesson` characters of an order (at least 2).
std::vector<std::string> koch_chars(const KochOrder &order, int lesson);

}  // namespace morse
