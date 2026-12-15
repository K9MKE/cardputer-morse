// SPDX-License-Identifier: GPL-3.0-or-later
#include "tone.h"

#include <algorithm>
#include <cmath>

namespace morse {

namespace {
constexpr double kPi = 3.14159265358979323846;
}

ToneSynth::ToneSynth(int sample_rate) : sample_rate_(sample_rate) { set_rise_ms(5.0); }

void ToneSynth::set_frequency(double hz) { freq_ = std::clamp(hz, 100.0, 3000.0); }

void ToneSynth::set_rise_ms(double ms) {
    ms = std::clamp(ms, 0.5, 20.0);
    ramp_step_ = 1.0 / (ms * 0.001 * sample_rate_);
}

void ToneSynth::set_volume(double v) { volume_ = std::clamp(v, 0.0, 1.0); }

void ToneSynth::render_add(int16_t *out, size_t frames) {
    const double inc = 2.0 * kPi * freq_ / sample_rate_;
    const double peak = 32000.0 * volume_ * volume_;  // rough loudness curve
    for (size_t i = 0; i < frames; ++i) {
        if (keyed_) {
            ramp_ = std::min(1.0, ramp_ + ramp_step_);
        } else {
            ramp_ = std::max(0.0, ramp_ - ramp_step_);
        }
        if (ramp_ <= 0.0) {
            // Silent: keep phase at zero so the next tone starts cleanly.
            phase_ = 0.0;
            continue;
        }
        const double env = 0.5 - 0.5 * std::cos(kPi * ramp_);
        const double s = std::sin(phase_) * env * peak;
        phase_ += inc;
        if (phase_ > 2.0 * kPi) phase_ -= 2.0 * kPi;
        const int v = out[i] + static_cast<int>(s);
        out[i] = static_cast<int16_t>(std::clamp(v, -32768, 32767));
    }
}

}  // namespace morse
