// SPDX-License-Identifier: GPL-3.0-or-later
// Electronic keyer: iambic A and B, Ultimatic, and straight key.
#pragma once

namespace morse {

enum class KeyerMode { IambicA, IambicB, Ultimatic, Straight };

struct KeyerParams {
    KeyerMode mode = KeyerMode::IambicB;
    double dit_ms = 60.0;
    double dah_ms = 180.0;
    bool swap_paddles = false;
    bool memory = true;  // dit/dah memory in Iambic A and Ultimatic
};

// Feed the keyer the paddle state and the current time, and it tells you
// whether the transmitter (tone) should be on. Call update() often: every
// audio block (about 1 ms) is plenty.
class Keyer {
public:
    void set_params(const KeyerParams &p) { p_ = p; }
    const KeyerParams &params() const { return p_; }

    // `left` is the dit paddle (tip), `right` the dah paddle (ring), before
    // any swap. For a straight key, wire it to `left`. In Straight mode
    // either contact keys (so a sideswiper works), and a contact closed for
    // longer than kStuckMs is ignored until it opens: a mono plug in the
    // stereo jack grounds the ring for good, and the key must still work.
    // Returns the key-down state.
    bool update(double now_ms, bool left, bool right);

    bool key_down() const { return key_down_; }

    static constexpr double kStuckMs = 2000.0;
    void reset();

private:
    enum class State { Idle, Element, Gap };
    enum class El { None, Dit, Dah };

    void start(El el, double now_ms);
    El choose_next(bool dit, bool dah);

    KeyerParams p_;
    State state_ = State::Idle;
    El current_ = El::None;
    El last_ = El::None;
    double until_ms_ = 0.0;
    bool dit_mem_ = false;
    bool dah_mem_ = false;
    bool squeezed_ = false;   // both paddles held at some point this element
    bool prev_dit_ = false;
    bool prev_dah_ = false;
    El last_pressed_ = El::None;  // for Ultimatic
    bool key_down_ = false;
    double left_since_ = -1.0;   // Straight mode: when each contact closed
    double right_since_ = -1.0;
};

}  // namespace morse
