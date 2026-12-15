// SPDX-License-Identifier: GPL-3.0-or-later
// Click-free sine tone with a raised-cosine envelope.
#pragma once

#include <cstddef>
#include <cstdint>

namespace morse {

class ToneSynth {
public:
    explicit ToneSynth(int sample_rate = 48000);

    void set_frequency(double hz);
    void set_rise_ms(double ms);
    void set_volume(double v);  // 0..1

    // Key the tone on or off. The envelope ramps over rise_ms so there is
    // no click at either edge.
    void set_keyed(bool on) { keyed_ = on; }
    bool keyed() const { return keyed_; }

    // True while any sound is still coming out (including a fading tail).
    bool sounding() const { return keyed_ || ramp_ > 0.0; }

    // Add the tone into `out` (mono, int16). Mixing is saturating.
    void render_add(int16_t *out, size_t frames);

    int sample_rate() const { return sample_rate_; }

private:
    int sample_rate_;
    double freq_ = 600.0;
    double phase_ = 0.0;
    double ramp_ = 0.0;       // 0..1 position along the envelope
    double ramp_step_ = 0.0;  // per-sample change of ramp_
    double volume_ = 0.7;
    bool keyed_ = false;
};

}  // namespace morse
