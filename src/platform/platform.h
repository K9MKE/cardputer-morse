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
    // Turn keyboard keying on or off (see Settings::keyboard_keying).
    // While on, the chosen keys drive the paddle or straight key and are
    // not reported by poll().
    virtual void set_keying(int mode) = 0;
    // Which device is being read, for the About screen.
    virtual std::string describe() const = 0;
};

// Keyboard for this build. On desktop, Left and Right Ctrl are also a
// paddle at all times.
std::unique_ptr<KeySource> make_key_source(morse::AudioEngine &engine);

// Keyboard keying: which role a key plays in a keying mode.
enum class KeyRole { None, Dit, Dah, Straight };
KeyRole keying_role(int mode, int key);

// Tracks keyboard keying keys and forwards them to the engine.
class KeyboardKeyer {
public:
    explicit KeyboardKeyer(morse::AudioEngine &e) : engine_(e) {}
    void set_mode(int mode);
    // Returns true if `key` is a keying key in the current mode (and so
    // must not be reported as a key press).
    bool handle(int key, bool down);

private:
    morse::AudioEngine &engine_;
    int mode_ = 0;
    bool dit_ = false, dah_ = false;
};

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
