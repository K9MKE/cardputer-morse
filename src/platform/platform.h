// SPDX-License-Identifier: GPL-3.0-or-later
// Hardware abstraction: audio output, keyboard and paddle input.
// The device build uses ALSA, evdev and the GPIO character device; the
// desktop build uses SDL2 for all three.
#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace morse {
class AudioEngine;
}

namespace platform {

// ---------------------------------------------------------------- keys
enum Key : int {
    // Printable keys use their ASCII code (upper-case letters for letters).
    K_NONE = 0,
    K_ENTER = 0x100,
    K_ESC,
    K_TAB,
    K_BACKSPACE,
    K_UP,
    K_DOWN,
    K_LEFT,
    K_RIGHT,
};

struct KeyEvent {
    int key = K_NONE;  // ASCII or a Key value
    bool fn = false;     // Fn (or Ctrl on desktop) held
};

class KeySource {
public:
    virtual ~KeySource() = default;
    // Returns true and fills `ev` if a key was pressed. Non-blocking.
    virtual bool poll(KeyEvent &ev) = 0;
};

// Keyboard for this build. On desktop it also feeds the simulated paddle
// ([ and ] or Left/Right Ctrl) into the engine.
std::unique_ptr<KeySource> make_key_source(morse::AudioEngine &engine);

// Human-readable name of a key, for hint bars ("Enter", "Esc", "A").
std::string key_name(int key);

// ---------------------------------------------------------------- audio
class AudioOut {
public:
    virtual ~AudioOut() = default;
    virtual bool start() = 0;
    virtual void stop() = 0;
    virtual std::string name() const = 0;
};

std::unique_ptr<AudioOut> make_audio_out(morse::AudioEngine &engine);

// ---------------------------------------------------------------- paddle
class PaddleIn {
public:
    virtual ~PaddleIn() = default;
    virtual bool start() = 0;
    virtual void stop() = 0;
    virtual std::string status() const = 0;
};

// Device: GPIO lines on the Grove port. Desktop: nullptr (the keyboard
// simulates the paddle instead).
std::unique_ptr<PaddleIn> make_paddle_in(morse::AudioEngine &engine);

}  // namespace platform
