// SPDX-License-Identifier: GPL-3.0-or-later
// Desktop keyboard through SDL2. LVGL's SDL driver drains the SDL event
// queue itself, so we watch events as they are added instead.
//
// Left Ctrl = dit and Right Ctrl = dah at all times; keyboard keying keys
// (Z and /, etc.) on keying screens.
#include <SDL2/SDL.h>

#include <atomic>
#include <deque>
#include <mutex>

#include "core/audio_engine.h"
#include "platform/platform.h"

namespace platform {
namespace {

class SdlKeys : public KeySource {
public:
    explicit SdlKeys(morse::AudioEngine &e) : engine_(e), keyer_(e) { SDL_AddEventWatch(&SdlKeys::watch, this); }

    uint32_t esc_held_ms() const override {
        const uint32_t since = esc_since_;
        return since ? SDL_GetTicks() - since : 0;
    }

    std::string describe() const override { return "SDL keyboard"; }

    void set_keying(int mode) override {
        std::lock_guard<std::mutex> lk(mu_);
        keyer_mode_ = mode;
        keyer_.set_mode(mode);
    }
    ~SdlKeys() override { SDL_DelEventWatch(&SdlKeys::watch, this); }

    bool poll(KeyEvent &ev) override {
        std::lock_guard<std::mutex> lk(mu_);
        if (queue_.empty()) return false;
        ev = queue_.front();
        queue_.pop_front();
        return true;
    }

private:
    static int watch(void *user, SDL_Event *e) {
        static_cast<SdlKeys *>(user)->handle(*e);
        return 0;
    }

    void handle(const SDL_Event &e) {
        if (e.type != SDL_KEYDOWN && e.type != SDL_KEYUP) return;
        const SDL_Keycode k = e.key.keysym.sym;
        const bool down = e.type == SDL_KEYDOWN;

        {
            // Keying keys: track press and release, ignore auto-repeat.
            int plain = (k >= 'a' && k <= 'z') ? k - 'a' + 'A' : (k >= 32 && k < 127 ? k : 0);
            std::lock_guard<std::mutex> lk(mu_);
            if (plain && keying_role(keyer_mode_, plain) != KeyRole::None) {
                if (!e.key.repeat) keyer_.handle(plain, down);
                return;
            }
        }
        if (k == SDLK_LCTRL) {
            left_ = down;
            engine_.set_paddles(left_, right_);
            return;
        }
        if (k == SDLK_RCTRL) {
            right_ = down;
            engine_.set_paddles(left_, right_);
            return;
        }
        if (k == SDLK_ESCAPE || k == SDLK_BACKQUOTE) {
            if (!down) {
                esc_since_ = 0;
            } else if (!e.key.repeat) {
                esc_since_ = SDL_GetTicks() | 1u;
            }
        }
        if (!down) return;

        KeyEvent ev;
        ev.fn = (e.key.keysym.mod & KMOD_ALT) != 0;  // Alt stands in for Fn
        const bool shift = (e.key.keysym.mod & KMOD_SHIFT) != 0;
        switch (k) {
            case SDLK_RETURN: case SDLK_KP_ENTER: ev.key = K_ENTER; break;
            case SDLK_ESCAPE: case SDLK_BACKQUOTE: ev.key = K_ESC; break;
            case SDLK_TAB: ev.key = K_TAB; break;
            case SDLK_BACKSPACE: ev.key = K_BACKSPACE; break;
            case SDLK_UP: ev.key = K_UP; break;
            case SDLK_DOWN: ev.key = K_DOWN; break;
            case SDLK_LEFT: ev.key = K_LEFT; break;
            case SDLK_RIGHT: ev.key = K_RIGHT; break;
            default:
                if (k >= 'a' && k <= 'z') {
                    ev.key = k - 'a' + 'A';
                } else if (k >= 32 && k < 127) {
                    ev.key = shift ? shifted(static_cast<char>(k)) : k;
                }
        }
        if (ev.key == K_NONE) return;
        std::lock_guard<std::mutex> lk(mu_);
        queue_.push_back(ev);
    }

    static int shifted(char c) {
        switch (c) {
            case '1': return '!'; case '2': return '@'; case '3': return '#';
            case '4': return '$'; case '5': return '%'; case '6': return '^';
            case '7': return '&'; case '8': return '*'; case '9': return '(';
            case '0': return ')'; case '-': return '_'; case '=': return '+';
            case ';': return ':'; case '\'': return '"'; case ',': return '<';
            case '.': return '>'; case '/': return '?';
            default: return c;
        }
    }

    morse::AudioEngine &engine_;
    std::mutex mu_;
    std::atomic<uint32_t> esc_since_{0};
    std::deque<KeyEvent> queue_;
    platform::KeyboardKeyer keyer_;
    int keyer_mode_ = 0;
    bool left_ = false, right_ = false;
};

}  // namespace

std::unique_ptr<KeySource> make_key_source(morse::AudioEngine &engine) {
    return std::make_unique<SdlKeys>(engine);
}

}  // namespace platform
