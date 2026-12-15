// SPDX-License-Identifier: GPL-3.0-or-later
// A WAV file as the decoder's input, played in a loop at real-time pace.
// Set CM_CAPTURE_WAV=/path/to/file.wav. Used for testing the decoder
// without a radio, on the desktop and on the device.
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <thread>
#include <vector>

#include "core/log.h"
#include "platform/platform.h"

namespace platform {
namespace {

class WavAudioIn : public AudioIn {
public:
    explicit WavAudioIn(std::string path) : path_(std::move(path)) { load(); }
    ~WavAudioIn() override { stop(); }

    bool start(Callback cb) override {
        if (samples_.empty()) return false;
        stop();
        cb_ = std::move(cb);
        running_ = true;
        thread_ = std::thread([this] { loop(); });
        return true;
    }

    void stop() override {
        running_ = false;
        if (thread_.joinable()) thread_.join();
    }

    int rate() const override { return rate_; }
    int channels() const override { return channels_; }
    std::string describe() const override {
        return samples_.empty() ? "WAV file (could not read " + path_ + ")" : "WAV file " + path_;
    }

private:
    void load() {
        std::ifstream f(path_, std::ios::binary);
        if (!f) return;
        std::vector<char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        if (d.size() < 44 || std::memcmp(d.data(), "RIFF", 4) != 0 || std::memcmp(d.data() + 8, "WAVE", 4) != 0) return;
        size_t pos = 12;
        int bits = 0;
        while (pos + 8 <= d.size()) {
            uint32_t len;
            std::memcpy(&len, d.data() + pos + 4, 4);
            const char *id = d.data() + pos;
            const char *body = d.data() + pos + 8;
            if (std::memcmp(id, "fmt ", 4) == 0 && len >= 16) {
                uint16_t ch, b;
                uint32_t r;
                std::memcpy(&ch, body + 2, 2);
                std::memcpy(&r, body + 4, 4);
                std::memcpy(&b, body + 14, 2);
                channels_ = ch;
                rate_ = static_cast<int>(r);
                bits = b;
            } else if (std::memcmp(id, "data", 4) == 0 && bits == 16) {
                const size_t n = std::min<size_t>(len, d.size() - pos - 8) / 2;
                samples_.resize(n);
                for (size_t i = 0; i < n; ++i) {
                    int16_t v;
                    std::memcpy(&v, body + 2 * i, 2);
                    samples_[i] = v / 32768.0f;
                }
                break;
            }
            pos += 8 + len + (len & 1);
        }
        if (samples_.empty()) morse::log::info("capture: %s is not a 16-bit PCM WAV", path_.c_str());
    }

    void loop() {
        const size_t frames = static_cast<size_t>(rate_) / 50;  // 20 ms chunks
        const size_t total = samples_.size() / channels_;
        size_t pos = 0;
        auto next = std::chrono::steady_clock::now();
        std::vector<float> buf(frames * channels_);
        while (running_) {
            for (size_t i = 0; i < frames; ++i) {
                for (int c = 0; c < channels_; ++c) buf[i * channels_ + c] = samples_[pos * channels_ + c];
                if (++pos >= total) pos = 0;
            }
            cb_(buf.data(), frames, channels_);
            next += std::chrono::milliseconds(20);
            std::this_thread::sleep_until(next);
        }
    }

    std::string path_;
    std::vector<float> samples_;
    int rate_ = 8000, channels_ = 1;
    Callback cb_;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

}  // namespace

std::unique_ptr<AudioIn> make_wav_audio_in(const std::string &path) { return std::make_unique<WavAudioIn>(path); }

}  // namespace platform
