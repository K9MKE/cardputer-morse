// SPDX-License-Identifier: GPL-3.0-or-later
#include "audio_engine.h"

#include <algorithm>
#include <cstring>
#include <sstream>

namespace morse {

AudioEngine::AudioEngine(int sample_rate) : sample_rate_(sample_rate), synth_(sample_rate) {}

void AudioEngine::apply(const Settings &s) {
    std::lock_guard<std::mutex> lk(mu_);
    synth_.set_frequency(s.tone_hz);
    base_hz_ = s.tone_hz;
    synth_.set_rise_ms(s.rise_ms);
    const double vol = s.muted ? 0.0 : s.volume / 100.0;
    synth_.set_volume(vol);
    clip_gain_ = vol * vol;
    keyer_.set_params(s.keyer_params());
    sidetone_ = s.sidetone;
    timing_ = s.timing_params();
    apply_word_gap_hint();
    if (s.char_wpm != char_wpm_) {
        char_wpm_ = s.char_wpm;
        decoder_.reset(char_wpm_);
    }
}

void AudioEngine::play_text(const std::string &text) {
    TimingParams tp;
    {
        std::lock_guard<std::mutex> lk(mu_);
        tp = timing_;
    }
    play_elements(render_text(text, compute_timing(tp)));
}

void AudioEngine::play_text_as(const std::string &text, int hz_offset, int wpm_offset) {
    TimingParams tp;
    double hz;
    {
        std::lock_guard<std::mutex> lk(mu_);
        tp = timing_;
        hz = base_hz_ + hz_offset;
    }
    const double ratio = tp.effective_wpm / tp.char_wpm;
    tp.char_wpm = std::clamp(tp.char_wpm + wpm_offset, 5.0, 60.0);
    tp.effective_wpm = std::min(tp.char_wpm, std::max(5.0, tp.char_wpm * ratio));
    play_elements(render_text(text, compute_timing(tp)), std::clamp(hz, 300.0, 1200.0));
}

void AudioEngine::play_text_at(const std::string &text, double wpm) {
    TimingParams tp;
    {
        std::lock_guard<std::mutex> lk(mu_);
        tp = timing_;
    }
    tp.char_wpm = tp.effective_wpm = std::clamp(wpm, 5.0, 60.0);
    play_elements(render_text(text, compute_timing(tp)));
}

void AudioEngine::play_words_as(const std::string &text, int hz_offset, double char_wpm, double effective_wpm,
                                int first_marker) {
    TimingParams tp;
    double hz;
    {
        std::lock_guard<std::mutex> lk(mu_);
        tp = timing_;
        hz = std::clamp(base_hz_ + hz_offset, 300.0, 1200.0);
    }
    tp.char_wpm = std::clamp(char_wpm, 5.0, 60.0);
    tp.effective_wpm = std::clamp(effective_wpm, 5.0, tp.char_wpm);
    const Timing t = compute_timing(tp);
    std::stringstream ss(text);
    std::string w;
    int i = 0;
    while (ss >> w) {
        if (i > 0) play_silence(t.word_gap_ms);
        play_marker(first_marker + i);
        play_elements(render_text(w, t), hz);
        ++i;
    }
}

void AudioEngine::play_elements(const std::vector<Element> &elems, double hz) {
    if (elems.empty()) return;
    std::lock_guard<std::mutex> lk(mu_);
    // Separate from anything already queued by a character gap of silence
    // is the caller's job (play_silence); just append.
    for (const auto &e : elems) queue_.push_back({e.on, e.ms, nullptr, hz});
    playing_.store(true);
}

void AudioEngine::play_marker(int id) {
    std::lock_guard<std::mutex> lk(mu_);
    queue_.push_back({false, 0.0, nullptr, 0.0, id});
    playing_.store(true);
}

void AudioEngine::play_silence(double ms) {
    if (ms <= 0) return;
    std::lock_guard<std::mutex> lk(mu_);
    queue_.push_back({false, ms, nullptr});
    playing_.store(true);
}

void AudioEngine::play_clip(PcmPtr clip) {
    if (!clip || clip->empty()) return;
    std::lock_guard<std::mutex> lk(mu_);
    queue_.push_back({false, 0.0, std::move(clip)});
    playing_.store(true);
}

void AudioEngine::stop_playback() {
    std::lock_guard<std::mutex> lk(mu_);
    queue_.clear();
    marker_.store(-1);
    in_element_ = false;
    element_on_ = false;
    clip_.reset();
}

std::string AudioEngine::take_decoded() {
    std::lock_guard<std::mutex> lk(mu_);
    std::string s;
    s.swap(decoded_);
    return s;
}

std::string AudioEngine::current_pattern() {
    std::lock_guard<std::mutex> lk(mu_);
    return decoder_.current_pattern();
}

double AudioEngine::keyed_wpm() {
    std::lock_guard<std::mutex> lk(mu_);
    return decoder_.wpm();
}

std::vector<AudioEngine::KeyEdge> AudioEngine::take_key_edges() {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<KeyEdge> out;
    out.swap(edges_);
    return out;
}

void AudioEngine::apply_word_gap_hint() {
    // Drills expect you to key with the spacing you hear, so the word gap
    // comes from the Farnsworth/effective timing. Free keying goes by your
    // own keyed speed and spacing instead.
    if (spacing_from_settings_) {
        const Timing t = compute_timing(timing_);
        decoder_.set_word_gap_ms((t.char_gap_ms + t.word_gap_ms) / 2.0);
    } else {
        decoder_.set_word_gap_ms(0.0);
    }
}

void AudioEngine::reset_decoder(bool spacing_from_settings) {
    std::lock_guard<std::mutex> lk(mu_);
    spacing_from_settings_ = spacing_from_settings;
    apply_word_gap_hint();
    decoder_.reset(char_wpm_);
    decoded_.clear();
}

void AudioEngine::render(int16_t *out, size_t frames) {
    std::memset(out, 0, frames * sizeof(int16_t));
    std::lock_guard<std::mutex> lk(mu_);

    // Work in small slices so keyer and playback edges land within ~0.7 ms.
    const size_t slice = std::max<size_t>(1, static_cast<size_t>(sample_rate_ / 1500));
    const double ms_per_frame = 1000.0 / sample_rate_;
    double now = now_ms_.load();
    size_t done = 0;
    while (done < frames) {
        const size_t n = std::min(slice, frames - done);

        // Keyer (you sending).
        const bool key = keyer_.update(now, left_.load(), right_.load()) || straight_.load();
        if (key != last_key_) {
            if (edges_.size() < 4000) edges_.push_back({key, now});
            decoder_.key(key, now);
            last_key_ = key;
        }
        decoder_.poll(now);
        decoded_ += decoder_.take();

        // Playback (the app sending, or speaking).
        bool play_on = false;
        if (!in_element_ && !clip_ && !queue_.empty()) {
            Item it = queue_.front();
            queue_.pop_front();
            if (it.marker >= 0) {
                marker_.store(it.marker);
            } else if (it.clip) {
                clip_ = it.clip;
                clip_pos_ = 0;
            } else {
                // Change pitch only at the start of a tone, when the
                // envelope is closed, so there is no click.
                if (it.on) synth_.set_frequency(it.hz > 0 ? it.hz : base_hz_);
                element_left_ms_ = it.ms;
                element_on_ = it.on;
                in_element_ = true;
            }
        }
        if (in_element_) {
            play_on = element_on_;
            element_left_ms_ -= n * ms_per_frame;
            if (element_left_ms_ <= 0) in_element_ = false;
        }

        synth_.set_keyed(play_on || (key && sidetone_));
        synth_.render_add(out + done, n);

        if (clip_) {
            const size_t k = std::min(n, clip_->size() - clip_pos_);
            for (size_t i = 0; i < k; ++i) {
                const int v = out[done + i] + static_cast<int>((*clip_)[clip_pos_ + i] * clip_gain_);
                out[done + i] = static_cast<int16_t>(std::clamp(v, -32768, 32767));
            }
            clip_pos_ += k;
            if (clip_pos_ >= clip_->size()) clip_.reset();
        }
        playing_.store(in_element_ || clip_ != nullptr || !queue_.empty());

        now += n * ms_per_frame;
        done += n;
    }
    now_ms_.store(now);

    // A faint noise floor (about -84 dBFS, inaudible), so the output is
    // never exact digital silence. Some speaker amplifiers and codecs mute
    // themselves on silence and wake a few milliseconds late, which clips
    // the start of each dit and dah between the gaps of Morse.
    for (size_t i = 0; i < frames; ++i) {
        dither_ = dither_ * 1664525u + 1013904223u;
        const int d = static_cast<int>((dither_ >> 30) & 3u) - 1;  // -1, 0, 1, 2
        out[i] = static_cast<int16_t>(std::clamp(out[i] + d, -32768, 32767));
    }
}

}  // namespace morse
