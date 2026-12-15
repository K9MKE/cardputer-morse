// SPDX-License-Identifier: GPL-3.0-or-later
// Device audio output through ALSA, on a real-time thread with a short
// buffer so paddle sidetone stays tight.
#include <alsa/asoundlib.h>
#include <pthread.h>
#include <sched.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

#include "core/audio_engine.h"
#include "platform/platform.h"

namespace platform {
namespace {

class AlsaAudio : public AudioOut {
public:
    explicit AlsaAudio(morse::AudioEngine &e) : engine_(e) {}
    ~AlsaAudio() override { stop(); }

    bool start() override {
        const char *dev = std::getenv("CM_ALSA_DEVICE");
        if (!dev || !*dev) dev = "default";
        int err = snd_pcm_open(&pcm_, dev, SND_PCM_STREAM_PLAYBACK, 0);
        if (err < 0) {
            std::fprintf(stderr, "audio: cannot open %s: %s\n", dev, snd_strerror(err));
            pcm_ = nullptr;
            return false;
        }
        // 10 ms total latency target.
        err = snd_pcm_set_params(pcm_, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 1,
                                 engine_.sample_rate(), 1, 10000);
        if (err < 0) {
            std::fprintf(stderr, "audio: set_params: %s\n", snd_strerror(err));
            snd_pcm_close(pcm_);
            pcm_ = nullptr;
            return false;
        }
        snd_pcm_uframes_t buffer = 0, period = 0;
        snd_pcm_get_params(pcm_, &buffer, &period);
        period_ = period ? period : 128;
        std::fprintf(stderr, "audio: %s, buffer %lu, period %lu frames\n", dev,
                     static_cast<unsigned long>(buffer), static_cast<unsigned long>(period_));
        running_ = true;
        thread_ = std::thread([this] { loop(); });
        return true;
    }

    void stop() override {
        running_ = false;
        if (thread_.joinable()) thread_.join();
        if (pcm_) snd_pcm_close(pcm_);
        pcm_ = nullptr;
    }

    std::string name() const override { return pcm_ ? "Speaker" : "No audio"; }

private:
    void loop() {
        // Real-time priority if allowed; carry on without it if not.
        sched_param sp{};
        sp.sched_priority = 50;
        pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);

        std::vector<int16_t> buf(period_);
        while (running_) {
            engine_.render(buf.data(), buf.size());
            snd_pcm_sframes_t n = snd_pcm_writei(pcm_, buf.data(), buf.size());
            if (n < 0) n = snd_pcm_recover(pcm_, static_cast<int>(n), 1);
            if (n < 0) {
                std::fprintf(stderr, "audio: write failed: %s\n", snd_strerror(static_cast<int>(n)));
                break;
            }
        }
    }

    morse::AudioEngine &engine_;
    snd_pcm_t *pcm_ = nullptr;
    snd_pcm_uframes_t period_ = 128;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

}  // namespace

std::unique_ptr<AudioOut> make_audio_out(morse::AudioEngine &engine) {
    return std::make_unique<AlsaAudio>(engine);
}

}  // namespace platform
