// SPDX-License-Identifier: GPL-3.0-or-later
// Decoder input on the device: ALSA capture from the ES8389 codec.
//
// The codec has two ADC channels. Stereo capture is asked for first, so
// the decoder can listen to both (the built-in mic and the headset mic
// usually land on different channels) and follow whichever hears the
// signal. The capture mixer controls are written to the log at start, to
// help map them on new hardware.
#include <alsa/asoundlib.h>

#include <atomic>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include "core/log.h"
#include "platform/platform.h"

namespace platform {
namespace {

void log_capture_controls() {
    snd_mixer_t *mixer = nullptr;
    if (snd_mixer_open(&mixer, 0) < 0) return;
    const char *card = std::getenv("CM_MIXER_CARD");
    if (!card || !*card) card = "default";
    if (snd_mixer_attach(mixer, card) < 0 || snd_mixer_selem_register(mixer, nullptr, nullptr) < 0 ||
        snd_mixer_load(mixer) < 0) {
        snd_mixer_close(mixer);
        return;
    }
    for (snd_mixer_elem_t *e = snd_mixer_first_elem(mixer); e; e = snd_mixer_elem_next(e)) {
        const char *name = snd_mixer_selem_get_name(e);
        std::string what;
        if (snd_mixer_selem_has_capture_volume(e)) {
            long lo = 0, hi = 0, v = 0;
            snd_mixer_selem_get_capture_volume_range(e, &lo, &hi);
            snd_mixer_selem_get_capture_volume(e, SND_MIXER_SCHN_FRONT_LEFT, &v);
            what += " capture volume " + std::to_string(v) + " of " + std::to_string(lo) + ".." + std::to_string(hi);
        }
        if (snd_mixer_selem_has_capture_switch(e)) {
            int on = 0;
            snd_mixer_selem_get_capture_switch(e, SND_MIXER_SCHN_FRONT_LEFT, &on);
            what += on ? " capture on" : " capture off";
        }
        if (snd_mixer_selem_is_enumerated(e)) {
            unsigned int item = 0;
            char buf[64];
            snd_mixer_selem_get_enum_item(e, SND_MIXER_SCHN_FRONT_LEFT, &item);
            if (snd_mixer_selem_get_enum_item_name(e, item, sizeof(buf), buf) == 0) what += std::string(" = ") + buf;
            what += " (options:";
            const int n = snd_mixer_selem_get_enum_items(e);
            for (int i = 0; i < n; ++i) {
                if (snd_mixer_selem_get_enum_item_name(e, i, sizeof(buf), buf) == 0) what += std::string(" ") + buf + ";";
            }
            what += ")";
        }
        if (snd_mixer_selem_has_playback_volume(e) && what.empty()) what = " playback";
        morse::log::info("mixer: '%s'%s", name, what.c_str());
    }
    snd_mixer_close(mixer);
}

class AlsaAudioIn : public AudioIn {
public:
    ~AlsaAudioIn() override { stop(); }

    bool start(Callback cb) override {
        stop();
        const char *dev = std::getenv("CM_CAPTURE_DEVICE");
        if (!dev || !*dev) dev = "default";
        dev_ = dev;
        if (!logged_) {
            logged_ = true;
            log_capture_controls();
        }
        // Stereo first, then mono; 8 kHz is plenty for CW and cheap, and
        // ALSA's plug layer converts from whatever the codec runs at.
        const int tries[][2] = {{2, 8000}, {1, 8000}, {2, 48000}, {1, 48000}};
        for (const auto &t : tries) {
            if (snd_pcm_open(&pcm_, dev, SND_PCM_STREAM_CAPTURE, 0) < 0) {
                pcm_ = nullptr;
                break;
            }
            if (snd_pcm_set_params(pcm_, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, t[0], t[1], 1,
                                   100000) == 0) {
                channels_ = t[0];
                rate_ = t[1];
                break;
            }
            snd_pcm_close(pcm_);
            pcm_ = nullptr;
        }
        if (!pcm_) {
            morse::log::info("capture: cannot open %s", dev);
            return false;
        }
        morse::log::info("capture: %s, %d channel(s) at %d Hz", dev, channels_, rate_);
        cb_ = std::move(cb);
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

    int rate() const override { return rate_; }
    int channels() const override { return channels_; }
    std::string describe() const override {
        return pcm_ ? "ALSA " + dev_ + ", " + std::to_string(channels_) + " ch, " + std::to_string(rate_) + " Hz"
                    : "ALSA capture " + (dev_.empty() ? std::string("default") : dev_) + " (closed)";
    }

private:
    void loop() {
        const size_t frames = static_cast<size_t>(rate_) / 50;  // 20 ms
        std::vector<int16_t> raw(frames * channels_);
        std::vector<float> buf(frames * channels_);
        while (running_) {
            snd_pcm_sframes_t n = snd_pcm_readi(pcm_, raw.data(), frames);
            if (n < 0) n = snd_pcm_recover(pcm_, static_cast<int>(n), 1);
            if (n < 0) {
                morse::log::info("capture: read failed: %s", snd_strerror(static_cast<int>(n)));
                break;
            }
            const size_t got = static_cast<size_t>(n) * channels_;
            for (size_t i = 0; i < got; ++i) buf[i] = raw[i] / 32768.0f;
            if (n > 0) cb_(buf.data(), static_cast<size_t>(n), channels_);
        }
    }

    snd_pcm_t *pcm_ = nullptr;
    std::string dev_;
    int rate_ = 8000, channels_ = 1;
    bool logged_ = false;
    Callback cb_;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

}  // namespace

std::unique_ptr<AudioIn> make_audio_in() {
    const char *wav = std::getenv("CM_CAPTURE_WAV");
    if (wav && *wav) return make_wav_audio_in(wav);
    return std::make_unique<AlsaAudioIn>();
}

}  // namespace platform
