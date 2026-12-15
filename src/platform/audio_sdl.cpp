// SPDX-License-Identifier: GPL-3.0-or-later
// Desktop audio output through SDL2.
#include <SDL2/SDL.h>

#include <cstdio>

#include "core/audio_engine.h"
#include "core/log.h"
#include "platform/platform.h"

namespace platform {
namespace {

class SdlAudio : public AudioOut {
public:
    explicit SdlAudio(morse::AudioEngine &e) : engine_(e) {}
    ~SdlAudio() override { stop(); }

    bool start() override {
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
            morse::log::info("audio: SDL init failed: %s", SDL_GetError());
            return false;
        }
        SDL_AudioSpec want{}, have{};
        want.freq = engine_.sample_rate();
        want.format = AUDIO_S16SYS;
        want.channels = 1;
        want.samples = 256;
        want.callback = &SdlAudio::callback;
        want.userdata = this;
        dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (!dev_) {
            morse::log::info("audio: no SDL audio device: %s", SDL_GetError());
            return false;
        }
        SDL_PauseAudioDevice(dev_, 0);
        return true;
    }

    void stop() override {
        if (dev_) SDL_CloseAudioDevice(dev_);
        dev_ = 0;
    }

    std::string name() const override { return dev_ ? "Speaker" : "No audio"; }

private:
    static void callback(void *user, Uint8 *stream, int len) {
        auto *self = static_cast<SdlAudio *>(user);
        self->engine_.render(reinterpret_cast<int16_t *>(stream), len / 2);
    }

    morse::AudioEngine &engine_;
    SDL_AudioDeviceID dev_ = 0;
};

}  // namespace

std::unique_ptr<AudioOut> make_audio_out(morse::AudioEngine &engine) {
    return std::make_unique<SdlAudio>(engine);
}

std::unique_ptr<PaddleIn> make_paddle_in(morse::AudioEngine &) { return nullptr; }

}  // namespace platform
