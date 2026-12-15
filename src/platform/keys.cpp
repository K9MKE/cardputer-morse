// SPDX-License-Identifier: GPL-3.0-or-later
#include "platform/platform.h"

#include "core/audio_engine.h"

namespace platform {

KeyRole keying_role(int mode, int key) {
    switch (mode) {
        case 1:
            if (key == 'Q') return KeyRole::Dit;
            if (key == 'P') return KeyRole::Dah;
            break;
        case 2:
            if (key == 'A') return KeyRole::Dit;
            if (key == 'L') return KeyRole::Dah;
            break;
        case 3:
            if (key == ' ') return KeyRole::Straight;
            break;
        default: break;
    }
    return KeyRole::None;
}

void KeyboardKeyer::set_mode(int mode) {
    if (mode == mode_) return;
    mode_ = mode;
    dit_ = dah_ = false;
    engine_.set_paddles(false, false);
    engine_.set_straight(false);
}

bool KeyboardKeyer::handle(int key, bool down) {
    switch (keying_role(mode_, key)) {
        case KeyRole::Dit: dit_ = down; break;
        case KeyRole::Dah: dah_ = down; break;
        case KeyRole::Straight: engine_.set_straight(down); return true;
        case KeyRole::None: return false;
    }
    engine_.set_paddles(dit_, dah_);
    return true;
}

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
        case K_MUTE: return "Mute";
        case K_VOLDOWN: return "VolDown";
        case K_VOLUP: return "VolUp";
        case ' ': return "Space";
        default: break;
    }
    if (key > 32 && key < 127) return std::string(1, static_cast<char>(key));
    return "?";
}

}  // namespace platform
