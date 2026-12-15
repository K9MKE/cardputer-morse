// SPDX-License-Identifier: GPL-3.0-or-later
// Device audio output through ALSA, on a real-time thread with a short
// buffer so paddle sidetone stays tight.
#include <alsa/asoundlib.h>
#include <pthread.h>
#include <sched.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include "core/audio_engine.h"
#include "core/log.h"
#include "platform/platform.h"

namespace platform {
namespace {

class AlsaAudio : public AudioOut {
public:
    explicit AlsaAudio(morse::AudioEngine &e) : engine_(e) {}
    ~AlsaAudio() override { stop(); }

    bool start() override {
        if (device_.empty()) {
            const char *env = std::getenv("CM_ALSA_DEVICE");
            device_ = env && *env ? env : "default";
            default_ = device_;
        }
        const char *dev = device_.c_str();
        // Bluetooth needs a deeper buffer or it stutters.
        const unsigned latency_us = device_.rfind("bluealsa", 0) == 0 || device_ == "pulse" ? 120000 : 10000;
        int err = snd_pcm_open(&pcm_, dev, SND_PCM_STREAM_PLAYBACK, 0);
        if (err < 0) {
            morse::log::info("audio: cannot open %s: %s", dev, snd_strerror(err));
            pcm_ = nullptr;
            return false;
        }
        // 10 ms total latency target.
        err = snd_pcm_set_params(pcm_, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 1,
                                 engine_.sample_rate(), 1, latency_us);
        if (err < 0) {
            morse::log::info("audio: set_params: %s", snd_strerror(err));
            snd_pcm_close(pcm_);
            pcm_ = nullptr;
            return false;
        }
        snd_pcm_uframes_t buffer = 0, period = 0;
        snd_pcm_get_params(pcm_, &buffer, &period);
        period_ = period ? period : 128;
        morse::log::info("audio: %s, buffer %lu, period %lu frames", dev,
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

    std::string name() const override { return pcm_ ? name_ : "No audio"; }

    bool switch_to(const std::string &device, const std::string &name) override {
        const std::string old_dev = device_, old_name = name_;
        stop();
        device_ = device.empty() ? default_ : device;
        name_ = device.empty() ? "Speaker" : name;
        if (start()) return true;
        device_ = old_dev;
        name_ = old_name;
        start();
        return false;
    }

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
                morse::log::info("audio: write failed: %s", snd_strerror(static_cast<int>(n)));
                break;
            }
        }
    }

    morse::AudioEngine &engine_;
    snd_pcm_t *pcm_ = nullptr;
    std::string device_, default_, name_ = "Speaker";
    snd_pcm_uframes_t period_ = 128;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

}  // namespace

std::unique_ptr<AudioOut> make_audio_out(morse::AudioEngine &engine) {
    return std::make_unique<AlsaAudio>(engine);
}

}  // namespace platform
