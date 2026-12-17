// SPDX-License-Identifier: GPL-3.0-or-later
// Device keyboard through evdev. Finds the CardputerZero keypad the same
// way M5Stack's example does, and translates key codes to characters.
//
// CM_INPUT_DEV overrides the device path. Settings > Debug logging (or
// CM_DEBUG_KEYS=1) logs raw key codes, which helps map new firmware.
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <ctime>
#include <sys/ioctl.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/audio_engine.h"
#include "core/log.h"
#include "platform/platform.h"

namespace platform {
namespace {

#define BITS_PER_LONG_ (8 * static_cast<int>(sizeof(long)))
#define NBITS_(x) (((x) + BITS_PER_LONG_ - 1) / BITS_PER_LONG_)
#define TEST_BIT_(bit, arr) ((arr)[(bit) / BITS_PER_LONG_] & (1UL << ((bit) % BITS_PER_LONG_)))

bool find_keypad(char *out, size_t out_sz) {
    const char *env = std::getenv("CM_INPUT_DEV");
    if (env && *env) {
        std::snprintf(out, out_sz, "%s", env);
        return true;
    }
    const char *stable = "/dev/input/by-path/platform-3f804000.i2c-event";
    if (access(stable, R_OK) == 0) {
        std::snprintf(out, out_sz, "%s", stable);
        return true;
    }
    DIR *d = opendir("/dev/input");
    if (!d) return false;
    bool found = false;
    while (dirent *ent = readdir(d)) {
        if (std::strncmp(ent->d_name, "event", 5) != 0) continue;
        char path[300];
        std::snprintf(path, sizeof(path), "/dev/input/%s", ent->d_name);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd < 0) continue;
        unsigned long evbits[NBITS_(EV_MAX)] = {0};
        unsigned long keybits[NBITS_(KEY_MAX)] = {0};
        bool ok = ioctl(fd, EVIOCGBIT(0, sizeof(evbits)), evbits) >= 0 && TEST_BIT_(EV_KEY, evbits) &&
                  !TEST_BIT_(EV_REL, evbits) &&
                  ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keybits)), keybits) >= 0 &&
                  (TEST_BIT_(KEY_ENTER, keybits) || TEST_BIT_(KEY_ESC, keybits));
        close(fd);
        if (ok) {
            std::snprintf(out, out_sz, "%s", path);
            found = true;
            break;
        }
    }
    closedir(d);
    return found;
}

class EvdevKeys : public KeySource {
public:
    explicit EvdevKeys(morse::AudioEngine &e) : keyer_(e) {
        char path[300] = {0};
        if (find_keypad(path, sizeof(path))) fd_ = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        desc_ = fd_ >= 0 ? path : "no keyboard found";
        morse::log::info("keys: %s", desc_.c_str());
        // The keyboard driver's own view of Fn/Sym/Shift (held, one-shot or
        // locked), when the kernel offers it.
        const char *mp = std::getenv("CM_MODIFIER_STATE");
        mod_fd_ = open(mp && *mp ? mp : "/sys/bus/i2c/devices/1-0034/modifier_state", O_RDONLY | O_CLOEXEC);
        const char *dbg = std::getenv("CM_DEBUG_KEYS");
        if (dbg && *dbg == '1') morse::log::set_debug(true);
    }

    uint32_t esc_held_ms() const override { return esc_since_ ? now_ms() - esc_since_ : 0; }

    std::string describe() const override { return desc_; }
    ~EvdevKeys() override {
        if (fd_ >= 0) close(fd_);
        if (mod_fd_ >= 0) close(mod_fd_);
    }

    void set_keying(int mode) override {
        mode_ = mode;
        keyer_.set_mode(mode);
    }

    bool poll(KeyEvent &out) override {
        if (fd_ < 0) return false;
        poll_modifiers(false);
        input_event ev;
        while (read(fd_, &ev, sizeof(ev)) == static_cast<ssize_t>(sizeof(ev))) {
            // The CardputerZero keyboard reports Fn and Sym taps only as
            // scan codes 66 and 67 (no key event); its Fn is sticky, so a
            // tap applies to the next key.
            if (ev.type == EV_MSC && ev.code == MSC_SCAN) {
                morse::log::debug_line("scan %d", ev.value);
                if (ev.value == 66) {
                    fn_latch_ = true;
                    latch_ms_ = now_ms();
                } else if (ev.value == 67) {
                    sym_latch_ = true;
                    latch_ms_ = now_ms();
                }
                continue;
            }
            if (ev.type != EV_KEY) continue;
            morse::log::debug_line("key code %d value %d", ev.code, ev.value);
            // A latch left unused for 5 s is dropped.
            if ((fn_latch_ || sym_latch_) && now_ms() - latch_ms_ > 5000) fn_latch_ = sym_latch_ = false;
            const bool down = ev.value != 0;  // 1 press, 2 auto-repeat
            if (ev.code == KEY_ESC || ev.code == KEY_GRAVE) {
                if (ev.value == 0) {
                    esc_since_ = 0;
                } else if (ev.value == 1) {
                    esc_since_ = now_ms() | 1u;
                }
            }
            switch (ev.code) {
                case KEY_LEFTSHIFT: case KEY_RIGHTSHIFT: shift_ = down; continue;
                case KEY_FN: case KEY_LEFTALT: case KEY_RIGHTALT: case KEY_LEFTCTRL:
                    fn_ = down;
                    continue;
                default: break;
            }
            // Keys whose Fn layer the driver sends as another key code
            // (Fn+Q arrives as KEY_PLAYPAUSE): Fn plus the key printed on
            // the cap, whether Fn was tapped, held or locked.
            if (const int base = fn_layer_key(ev.code)) {
                if (ev.value != 0) {
                    fn_used_ = true;
                    fn_consumed_ = false;
                    fn_latch_ = sym_latch_ = false;
                }
                if (ev.value == 0) continue;
                out.key = base;
                out.fn = true;
                return true;
            }
            bool fn = fn_ || fn_latch_;
            if (ev.value != 0 && mod_ok_) {
                // The driver knows best: Fn held, one-shot or locked. A
                // one-shot Fn may already read as off by the time its key
                // arrives, so a Fn that just went off still counts. Keys
                // whose Fn layer is the plain letter (R, T, Y, G, V) rely
                // on this alone, and the driver can drop a tapped Fn before
                // the next key if that key comes slowly, so a Fn tap seen
                // as scan code 66 (and not yet used) counts too.
                poll_modifiers(true);
                if (fn_consumed_ && now_ms() - consumed_ms_ > 300) fn_consumed_ = false;
                fn = fn_ || drv_fn_ != 0 || fn_consumed_ || fn_latch_;
                fn_latch_ = false;
                sym_latch_ = false;
                if (ev.value == 1) {
                    fn_consumed_ = false;
                    // This key used up a tapped Fn: the Fn going off after
                    // it must not carry over to the next key.
                    if (fn) fn_used_ = true;
                }
            }
            if (!fn) {
                // Keying keys: track press and release, ignore auto-repeat.
                const bool saved = shift_;
                shift_ = false;
                const int plain = translate(ev.code);
                shift_ = saved;
                if (keying_role(mode_, plain) != KeyRole::None) {
                    if (ev.value != 2) keyer_.handle(plain, down);
                    continue;
                }
            }
            if (!down) continue;
            const bool held_fn = fn_;
            fn_ = fn;
            int k = translate(ev.code);
            if (sym_latch_ && !fn) k = sym_translate(ev.code, k);
            fn_ = held_fn;
            if (k == K_NONE) continue;
            if (ev.value == 1) fn_latch_ = sym_latch_ = false;
            out.key = k;
            out.fn = fn;
            return true;
        }
        return false;
    }

    bool fn_pending() const override { return fn_latch_ || sym_latch_ || (mod_ok_ && drv_fn_ != 0); }

private:
    // Track the driver's Fn state (every 20 ms, or now if `force`).
    void poll_modifiers(bool force) {
        if (mod_fd_ < 0) return;
        const uint32_t t = now_ms();
        if (!force && t - mod_read_ms_ < 20) return;
        mod_read_ms_ = t;
        int f = 0, y = 0;
        if (!read_modifiers(f, y)) {
            if (++mod_fail_ > 20 && !mod_ok_) {
                close(mod_fd_);
                mod_fd_ = -1;
                morse::log::info("keys: modifier state unreadable, using scan codes");
            }
            return;
        }
        if (!mod_ok_) morse::log::info("keys: modifier state from the driver");
        mod_ok_ = true;
        if (drv_fn_ == 0 && f != 0) fn_used_ = false;  // a new Fn
        if (drv_fn_ != 0 && f == 0 && !fn_used_) {
            fn_consumed_ = true;
            consumed_ms_ = t;
        }
        drv_fn_ = f;
    }

    // Read "fn=N sym=N" from the driver's modifier_state file (0 = off).
    bool read_modifiers(int &fn, int &sym) {
        if (mod_fd_ < 0) return false;
        char buf[256];
        const ssize_t n = pread(mod_fd_, buf, sizeof(buf) - 1, 0);
        if (n <= 0) return false;
        buf[n] = '\0';
        const char *f = std::strstr(buf, "fn=");
        const char *y = std::strstr(buf, "sym=");
        if (!f || !y) return false;
        fn = std::atoi(f + 3);
        sym = std::atoi(y + 4);
        return true;
    }

    // The driver's Fn layer (keymap2 of the device tree): the key codes it
    // sends for Fn plus a key that has no code of its own there. Returns
    // the letter or digit on the cap, or 0. Fn+A/S/D (mute and volume),
    // Fn+F/Z/X/C (arrows) and Fn+Backspace keep their own meaning, and
    // Fn+R, Fn+T, Fn+Y, Fn+G and Fn+V send the plain letter, which the
    // modifier state marks as Fn.
    static int fn_layer_key(int code) {
        switch (code) {
            case KEY_PLAYPAUSE: return 'Q';
            case KEY_PREVIOUSSONG: return 'W';
            case KEY_NEXTSONG: return 'E';
            case KEY_BRIGHTNESSDOWN: return 'U';
            case KEY_BRIGHTNESSUP: return 'I';
            case KEY_F11: return 'O';
            case KEY_F12: return 'P';
            case KEY_HELP: return 'H';
            case KEY_SYSRQ: return 'J';
            case KEY_HOME: return 'K';
            case KEY_PAGEUP: return 'L';
            case KEY_INSERT: return 'B';
            case KEY_END: return 'N';
            case KEY_PAGEDOWN: return 'M';
            case KEY_F1: return '1';
            case KEY_F2: return '2';
            case KEY_F3: return '3';
            case KEY_F4: return '4';
            case KEY_F5: return '5';
            case KEY_F6: return '6';
            case KEY_F7: return '7';
            case KEY_F8: return '8';
            case KEY_F9: return '9';
            case KEY_F10: return '0';
            default: return 0;
        }
    }

    // Sym layer for the keys the app uses (speed brackets).
    static int sym_translate(int code, int k) {
        switch (code) {
            case KEY_LEFTBRACE: return '{';
            case KEY_RIGHTBRACE: return '}';
            default: return k;
        }
    }

    int translate(int code) const {
        // Fn plus ; , . / are the arrow keys on the Cardputer layout, in
        // case the keyboard driver does not translate them itself.
        if (fn_) {
            switch (code) {
                case KEY_SEMICOLON: return K_UP;
                case KEY_DOT: return K_DOWN;
                case KEY_COMMA: return K_LEFT;
                case KEY_SLASH: return K_RIGHT;
                case KEY_GRAVE: return K_ESC;
                default: break;
            }
        }
        switch (code) {
            case KEY_ENTER: case KEY_KPENTER: return K_ENTER;
            case KEY_ESC: case KEY_GRAVE: return K_ESC;
            case KEY_TAB: return K_TAB;
            case KEY_BACKSPACE: case KEY_DELETE: return K_BACKSPACE;
            case KEY_UP: return K_UP;
            case KEY_DOWN: return K_DOWN;
            case KEY_LEFT: return K_LEFT;
            case KEY_RIGHT: return K_RIGHT;
            case KEY_MUTE: return K_MUTE;
            case KEY_VOLUMEDOWN: return K_VOLDOWN;
            case KEY_VOLUMEUP: return K_VOLUP;
            case KEY_SPACE: return ' ';
            default: break;
        }
        static const struct { int code; char plain, shifted; } map[] = {
            {KEY_A, 'A', 'A'}, {KEY_B, 'B', 'B'}, {KEY_C, 'C', 'C'}, {KEY_D, 'D', 'D'},
            {KEY_E, 'E', 'E'}, {KEY_F, 'F', 'F'}, {KEY_G, 'G', 'G'}, {KEY_H, 'H', 'H'},
            {KEY_I, 'I', 'I'}, {KEY_J, 'J', 'J'}, {KEY_K, 'K', 'K'}, {KEY_L, 'L', 'L'},
            {KEY_M, 'M', 'M'}, {KEY_N, 'N', 'N'}, {KEY_O, 'O', 'O'}, {KEY_P, 'P', 'P'},
            {KEY_Q, 'Q', 'Q'}, {KEY_R, 'R', 'R'}, {KEY_S, 'S', 'S'}, {KEY_T, 'T', 'T'},
            {KEY_U, 'U', 'U'}, {KEY_V, 'V', 'V'}, {KEY_W, 'W', 'W'}, {KEY_X, 'X', 'X'},
            {KEY_Y, 'Y', 'Y'}, {KEY_Z, 'Z', 'Z'},
            {KEY_1, '1', '!'}, {KEY_2, '2', '@'}, {KEY_3, '3', '#'}, {KEY_4, '4', '$'},
            {KEY_5, '5', '%'}, {KEY_6, '6', '^'}, {KEY_7, '7', '&'}, {KEY_8, '8', '*'},
            {KEY_9, '9', '('}, {KEY_0, '0', ')'},
            {KEY_MINUS, '-', '_'}, {KEY_EQUAL, '=', '+'}, {KEY_LEFTBRACE, '[', '{'},
            {KEY_RIGHTBRACE, ']', '}'}, {KEY_BACKSLASH, '\\', '|'}, {KEY_SEMICOLON, ';', ':'},
            {KEY_APOSTROPHE, '\'', '"'}, {KEY_COMMA, ',', '<'}, {KEY_DOT, '.', '>'},
            {KEY_SLASH, '/', '?'},
        };
        for (const auto &m : map) {
            if (m.code == code) return shift_ ? m.shifted : m.plain;
        }
        return K_NONE;
    }

    platform::KeyboardKeyer keyer_;
    int mode_ = 0;
    int fd_ = -1;
    bool shift_ = false;
    bool fn_ = false;
    bool fn_latch_ = false, sym_latch_ = false;
    int mod_fd_ = -1, drv_fn_ = 0, mod_fail_ = 0;
    bool mod_ok_ = false, fn_consumed_ = false, fn_used_ = false;
    uint32_t mod_read_ms_ = 0, consumed_ms_ = 0;
    uint32_t latch_ms_ = 0;
    uint32_t esc_since_ = 0;
    static uint32_t now_ms() {
        timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        return static_cast<uint32_t>(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
    }
    std::string desc_;
};

}  // namespace

std::unique_ptr<KeySource> make_key_source(morse::AudioEngine &engine) {
    return std::make_unique<EvdevKeys>(engine);
}

}  // namespace platform
