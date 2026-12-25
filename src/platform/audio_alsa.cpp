// SPDX-License-Identifier: GPL-3.0-or-later
// Device audio output through ALSA, on a real-time thread with a short
// buffer so paddle sidetone stays tight.
#include <alsa/asoundlib.h>
#include <pthread.h>
#include <sched.h>
#include <unistd.h>

#include <algorithm>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <cerrno>
#include <chrono>
#include <thread>
#include <vector>

#include "core/audio_engine.h"
#include "core/audio_problem.h"
#include "core/log.h"
#include "platform/platform.h"

namespace platform {
namespace {

// True if a PipeWire server is running for this user.
bool pipewire_running() {
    const char *dir = std::getenv("XDG_RUNTIME_DIR");
    return dir && *dir && access((std::string(dir) + "/pipewire-0").c_str(), F_OK) == 0;
}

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
        int err = snd_pcm_open(&pcm_, dev, SND_PCM_STREAM_PLAYBACK, 0);
        if (err < 0) {
            pcm_ = nullptr;
            return failed("cannot open", err);
        }
        // The buffer: as short as is safe, so sidetone follows the paddle.
        // A sound server (PipeWire, PulseAudio) or Bluetooth in the path
        // needs more, or the tone comes out raspy from underruns.
        const snd_pcm_type_t type = snd_pcm_type(pcm_);
        plugin_ = type == SND_PCM_TYPE_IOPLUG || type == SND_PCM_TYPE_EXTPLUG ||
                  device_.rfind("bluealsa", 0) == 0 || device_ == "pulse";
        // Auto: generous enough for a busy Pi Zero class CPU (voice clips,
        // network fetches, the sound server), and never below what this
        // run has already learned it needs.
        latency_ms_ = buffer_ms_ > 0                         ? buffer_ms_
                      : device_.rfind("bluealsa", 0) == 0 ? 150
                      : plugin_                             ? 100
                                                            : 40;
        if (buffer_ms_ == 0) latency_ms_ = std::max(latency_ms_, learned_ms_);
        if (!configure()) {
            snd_pcm_close(pcm_);
            pcm_ = nullptr;
            return false;
        }
        morse::log::info("audio: %s (%s), %d ms buffer%s", dev, snd_pcm_type_name(type), latency_ms_,
                         buffer_ms_ > 0 ? " (set in Settings)" : "");
        last_err_ = 0;
        underruns_ = 0;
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

    void set_buffer_ms(int ms) override {
        if (ms == buffer_ms_) return;
        buffer_ms_ = ms;
        if (pcm_) {
            stop();
            if (!start()) forget_device();
        }
    }

    bool switch_to(const std::string &device, const std::string &name) override {
        const std::string old_dev = device_, old_name = name_;
        stop();
        device_ = device.empty() ? default_ : device;
        name_ = device.empty() ? "Speaker" : name;
        if (start()) return true;
        device_ = old_dev;
        name_ = old_name;
        if (!start()) forget_device();
        return false;
    }

    bool retry() override { return pcm_ || start(); }

    std::string problem() const override {
        const int err = last_err_;
        if (pcm_ || !err) return "";
        return morse::audio_problem_text(err, snd_strerror(err), pipewire_running());
    }

private:
    // The device in use would not reopen. Retries should go for the
    // speaker, not for headphones that may be gone.
    void forget_device() {
        device_ = default_;
        name_ = "Speaker";
    }

    // Note why the device is not usable. Retries fail the same way every
    // few seconds, so each reason is logged once. Returns false.
    bool failed(const char *what, int err) {
        if (err != last_err_) morse::log::info("audio: %s %s: %s", what, device_.c_str(), snd_strerror(err));
        last_err_ = err;
        return false;
    }

    bool configure() {
        int err = snd_pcm_set_params(pcm_, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 1,
                                     engine_.sample_rate(), 1, static_cast<unsigned>(latency_ms_) * 1000u);
        if (err < 0) return failed("cannot set up", err);
        snd_pcm_uframes_t buffer = 0, period = 0;
        snd_pcm_get_params(pcm_, &buffer, &period);
        period_ = period ? period : 128;
        morse::log::info("audio: buffer %lu, period %lu frames", static_cast<unsigned long>(buffer),
                         static_cast<unsigned long>(period_));
        return true;
    }

    void loop() {
        // Real-time priority if allowed; carry on without it if not.
        sched_param sp{};
        sp.sched_priority = 50;
        pthread_setschedparam(pthread_self(), SCHED_FIFO, &sp);

        std::vector<int16_t> buf(period_);
        auto now = [] { return std::chrono::steady_clock::now(); };
        auto window = now();
        int recent = 0;
        while (running_) {
            if (buf.size() != period_) buf.resize(period_);
            engine_.render(buf.data(), buf.size());
            snd_pcm_sframes_t n = snd_pcm_writei(pcm_, buf.data(), buf.size());
            if (n >= 0 && static_cast<size_t>(n) < buf.size() && short_logs_ < 20) {
                ++short_logs_;
                morse::log::info("audio: short write %ld of %zu frames", static_cast<long>(n), buf.size());
            }
            if (n < 0 && n != -EPIPE && err_logs_ < 20) {
                ++err_logs_;
                morse::log::info("audio: write error: %s", snd_strerror(static_cast<int>(n)));
            }
            if (n == -EPIPE && underruns_ < 50) morse::log::info("audio: underrun %d at %d ms buffer", underruns_ + 1, latency_ms_);
            if (n == -EPIPE) {
                // Underrun: the sound broke up. Several close together mean
                // the buffer is too short for this system: double it.
                ++underruns_;
                if (now() - window > std::chrono::seconds(10)) {
                    window = now();
                    recent = 0;
                }
                if (++recent >= 2 && buffer_ms_ == 0 && latency_ms_ < 320) {
                    latency_ms_ = std::min(latency_ms_ * 2, 320);
                    learned_ms_ = latency_ms_;
                    recent = 0;
                    morse::log::info("audio: %d underruns, raising the buffer to %d ms", underruns_, latency_ms_);
                    snd_pcm_drop(pcm_);
                    if (!configure()) break;
                    snd_pcm_prepare(pcm_);
                    continue;
                }
            }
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
    int buffer_ms_ = 0;   // from Settings; 0 = automatic
    int latency_ms_ = 20;  // in use
    int underruns_ = 0;
    int learned_ms_ = 0;
    int short_logs_ = 0, err_logs_ = 0;  // raised by underruns; kept across device switches
    std::atomic<int> last_err_{0};  // why the last open failed; 0 = it did not
    bool plugin_ = false;
    snd_pcm_uframes_t period_ = 128;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

}  // namespace

std::unique_ptr<AudioOut> make_audio_out(morse::AudioEngine &engine) {
    return std::make_unique<AlsaAudio>(engine);
}

}  // namespace platform
