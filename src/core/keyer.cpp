// SPDX-License-Identifier: GPL-3.0-or-later
#include "keyer.h"

namespace morse {

void Keyer::reset() {
    state_ = State::Idle;
    current_ = last_ = El::None;
    dit_mem_ = dah_mem_ = squeezed_ = false;
    prev_dit_ = prev_dah_ = false;
    last_pressed_ = El::None;
    key_down_ = false;
    left_since_ = right_since_ = -1.0;
}

void Keyer::start(El el, double now_ms) {
    state_ = State::Element;
    current_ = el;
    squeezed_ = false;
    until_ms_ = now_ms + (el == El::Dit ? p_.dit_ms : p_.dah_ms);
    key_down_ = true;
    if (el == El::Dit) dit_mem_ = false;
    if (el == El::Dah) dah_mem_ = false;
}

Keyer::El Keyer::choose_next(bool dit, bool dah) {
    const bool want_dit = dit || dit_mem_;
    const bool want_dah = dah || dah_mem_;
    if (p_.mode == KeyerMode::Ultimatic) {
        if (dit && dah) return last_pressed_ == El::None ? El::Dit : last_pressed_;
        if (dit) return El::Dit;
        if (dah) return El::Dah;
        if (dit_mem_) return El::Dit;
        if (dah_mem_) return El::Dah;
        return El::None;
    }
    // Iambic: alternate when both are wanted.
    if (want_dit && want_dah) return last_ == El::Dit ? El::Dah : El::Dit;
    if (want_dit) return El::Dit;
    if (want_dah) return El::Dah;
    return El::None;
}

bool Keyer::update(double now_ms, bool left, bool right) {
    const bool dit = p_.swap_paddles ? right : left;
    const bool dah = p_.swap_paddles ? left : right;

    if (p_.mode == KeyerMode::Straight) {
        auto live = [now_ms](bool closed, double &since) {
            if (!closed) {
                since = -1.0;
                return false;
            }
            if (since < 0.0) since = now_ms;
            return now_ms - since < kStuckMs;
        };
        const bool l = live(left, left_since_);
        const bool r = live(right, right_since_);
        key_down_ = l || r;
        prev_dit_ = dit;
        prev_dah_ = dah;
        return key_down_;
    }

    const bool dit_edge = dit && !prev_dit_;
    const bool dah_edge = dah && !prev_dah_;
    if (dit_edge) last_pressed_ = El::Dit;
    if (dah_edge) last_pressed_ = El::Dah;

    // Paddle memory while an element or its gap is running.
    if (state_ != State::Idle) {
        // Mode B latches the other paddle at any time. Mode A (with memory
        // on) latches only during the gap, so a squeeze released inside an
        // element sends nothing more. Ultimatic latches when memory is on.
        bool latch_edges = false;
        if (p_.mode == KeyerMode::IambicB) latch_edges = true;
        if (p_.mode == KeyerMode::Ultimatic) latch_edges = p_.memory;
        if (p_.mode == KeyerMode::IambicA) latch_edges = p_.memory && state_ == State::Gap;
        if (latch_edges) {
            if (dit_edge && !(state_ == State::Element && current_ == El::Dit)) dit_mem_ = true;
            if (dah_edge && !(state_ == State::Element && current_ == El::Dah)) dah_mem_ = true;
        }
        if (state_ == State::Element && dit && dah) squeezed_ = true;
        if (p_.mode == KeyerMode::IambicB && squeezed_) {
            // Mode B: a squeeze during an element earns one more element of
            // the opposite kind, even if both paddles are released.
            if (current_ == El::Dit) dah_mem_ = true;
            if (current_ == El::Dah) dit_mem_ = true;
        }
    }

    // Advance through any transitions that are due.
    for (int guard = 0; guard < 8; ++guard) {
        if (state_ == State::Idle) {
            El el = choose_next(dit, dah);
            if (el == El::None) break;
            if (dit && dah) el = El::Dit;  // both pressed at once: dit first
            start(el, now_ms);
            break;
        }
        if (now_ms < until_ms_) break;
        if (state_ == State::Element) {
            last_ = current_;
            state_ = State::Gap;
            key_down_ = false;
            until_ms_ += p_.dit_ms;
            continue;
        }
        // Gap finished: next element, or idle.
        El el = choose_next(dit, dah);
        if (el == El::None) {
            state_ = State::Idle;
            current_ = El::None;
            break;
        }
        const double t = until_ms_;
        start(el, t);
    }

    prev_dit_ = dit;
    prev_dah_ = dah;
    return key_down_;
}

}  // namespace morse
