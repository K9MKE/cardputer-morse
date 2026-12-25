// SPDX-License-Identifier: GPL-3.0-or-later
// Hardware abstraction: audio output, keyboard and paddle input.
// The device build uses ALSA, evdev and the GPIO character device; the
// desktop build uses SDL2 for all three.
#pragma once

#include <cstdint>
#include <functional>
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
    K_MUTE,
    K_VOLDOWN,
    K_VOLUP,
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
    // How long Esc has been held down, in ms; 0 while it is up. The
    // CardputerZero launcher closes an app when Esc is held for 3 s.
    virtual uint32_t esc_held_ms() const { return 0; }
    // True while a tapped Fn or Sym is waiting for the next key.
    virtual bool fn_pending() const { return false; }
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
    // Switch to another ALSA device (such as Bluetooth through BlueALSA),
    // shown as `name`. Empty `device` goes back to the default. On failure
    // the old device is reopened and false is returned.
    // Output buffer in ms (0 = automatic); reopens the device if needed.
    virtual void set_buffer_ms(int ms) { (void)ms; }
    virtual bool switch_to(const std::string &device, const std::string &name) {
        (void)device;
        (void)name;
        return false;
    }
    // Try again to open an output that would not open (the card may have
    // been busy). True if there is sound now.
    virtual bool retry() { return false; }
    // Why there is no sound, in plain words; empty if there is, or if the
    // reason is not known.
    virtual std::string problem() const { return ""; }
};

std::unique_ptr<AudioOut> make_audio_out(morse::AudioEngine &engine);

// ---------------------------------------------------------------- capture
// Audio input for the decoder: the built-in mic, or the headset jack's mic
// contact (a radio's audio through a suitable cable).
class AudioIn {
public:
    // Called on the capture thread with interleaved samples in -1..1.
    using Callback = std::function<void(const float *samples, size_t frames, int channels)>;
    virtual ~AudioIn() = default;
    virtual bool start(Callback cb) = 0;
    virtual void stop() = 0;
    virtual int rate() const = 0;
    virtual int channels() const = 0;
    // What is being read, for the About screen and the log.
    virtual std::string describe() const = 0;
};

// The capture device for this build. If CM_CAPTURE_WAV names a WAV file,
// it is played in a loop instead, at real-time pace (for testing).
std::unique_ptr<AudioIn> make_audio_in();
// The WAV file player behind CM_CAPTURE_WAV.
std::unique_ptr<AudioIn> make_wav_audio_in(const std::string &path);

// ---------------------------------------------------------------- paddle
class PaddleIn {
public:
    virtual ~PaddleIn() = default;
    // GPIO lines to read; call before start(). CM_GPIO_DIT / CM_GPIO_DAH
    // still override them.
    virtual void set_lines(int dit, int dah, const std::string &where) = 0;
    virtual bool start() = 0;
    virtual void stop() = 0;
    virtual std::string status() const = 0;
};

// Device: GPIO lines (Grove port or key cap). Desktop: nullptr (the keyboard
// simulates the paddle instead).
std::unique_ptr<PaddleIn> make_paddle_in(morse::AudioEngine &engine);

}  // namespace platform
