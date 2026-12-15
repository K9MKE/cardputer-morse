// SPDX-License-Identifier: GPL-3.0-or-later
// Decoder input on the desktop: the default SDL recording device.
#include <SDL2/SDL.h>

#include <cstdlib>
#include <string>

#include "core/log.h"
#include "platform/platform.h"

namespace platform {
namespace {

class SdlAudioIn : public AudioIn {
public:
    ~SdlAudioIn() override { stop(); }

    bool start(Callback cb) override {
        stop();
        cb_ = std::move(cb);
        if (!(SDL_WasInit(SDL_INIT_AUDIO) & SDL_INIT_AUDIO)) SDL_InitSubSystem(SDL_INIT_AUDIO);
        SDL_AudioSpec want{}, have{};
        want.freq = 8000;
        want.format = AUDIO_F32SYS;
        want.channels = 2;
        want.samples = 256;
        want.callback = &SdlAudioIn::on_audio;
        want.userdata = this;
        dev_ = SDL_OpenAudioDevice(nullptr, 1, &want, &have, SDL_AUDIO_ALLOW_CHANNELS_CHANGE);
        if (!dev_) {
            morse::log::info("capture: no recording device: %s", SDL_GetError());
            return false;
        }
        rate_ = have.freq;
        channels_ = have.channels;
        morse::log::info("capture: SDL, %d channel(s) at %d Hz", channels_, rate_);
        SDL_PauseAudioDevice(dev_, 0);
        return true;
    }

    void stop() override {
        if (dev_) SDL_CloseAudioDevice(dev_);
        dev_ = 0;
    }

    int rate() const override { return rate_; }
    int channels() const override { return channels_; }
    std::string describe() const override {
        return dev_ ? "SDL recording, " + std::to_string(channels_) + " ch, " + std::to_string(rate_) + " Hz"
                    : "SDL recording (closed)";
    }

private:
    static void on_audio(void *user, Uint8 *stream, int len) {
        auto *self = static_cast<SdlAudioIn *>(user);
        const size_t frames = static_cast<size_t>(len) / sizeof(float) / self->channels_;
        self->cb_(reinterpret_cast<const float *>(stream), frames, self->channels_);
    }

    SDL_AudioDeviceID dev_ = 0;
    int rate_ = 8000, channels_ = 1;
    Callback cb_;
};

}  // namespace

std::unique_ptr<AudioIn> make_audio_in() {
    const char *wav = std::getenv("CM_CAPTURE_WAV");
    if (wav && *wav) return make_wav_audio_in(wav);
    return std::make_unique<SdlAudioIn>();
}

}  // namespace platform
