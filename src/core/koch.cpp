// SPDX-License-Identifier: GPL-3.0-or-later
#include "koch.h"

#include <algorithm>

namespace morse {

const KochOrder &koch_lcwo() {
    static const KochOrder o{
        "LCWO",
        {"K", "M", "U", "R", "E", "S", "N", "A", "P", "T", "L", "W", "I", ".",
         "J", "Z", "=", "F", "O", "Y", ",", "V", "G", "5", "/", "Q", "9", "2",
         "H", "3", "8", "B", "?", "4", "7", "C", "1", "D", "6", "0", "X"}};
    return o;
}

std::vector<std::string> koch_chars(const KochOrder &order, int lesson) {
    const int n = std::clamp(lesson, 2, static_cast<int>(order.chars.size()));
    return {order.chars.begin(), order.chars.begin() + n};
}

}  // namespace morse
