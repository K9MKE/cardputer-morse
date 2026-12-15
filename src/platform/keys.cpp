// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/platform.h"

namespace platform {

std::string key_name(int key) {
    switch (key) {
        case K_ENTER: return "Enter";
        case K_ESC: return "Esc";
        case K_TAB: return "Tab";
        case K_BACKSPACE: return "Del";
        case K_UP: return "Up";
        case K_DOWN: return "Down";
        case K_LEFT: return "Left";
        case K_RIGHT: return "Right";
        case ' ': return "Space";
        default: break;
    }
    if (key > 32 && key < 127) return std::string(1, static_cast<char>(key));
    return "?";
}

}  // namespace platform
