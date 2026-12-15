// SPDX-License-Identifier: GPL-3.0-or-later
// Decodes Morse from audio (microphone or line-in).
//
// The chain, each stage chosen for weak, drifting, hand-sent signals:
//
//  1. Tone finder. A 1024-point FFT every 32 ms, with a peak-hold average
//     that suits on-off keying, finds the strongest steady tone in the CW
//     band and locks to it. Manual tuning overrides it.
//  2. Narrow detector. The audio is mixed to baseband at the locked tone
//     and integrated in 4 ms blocks, then passed through a matched filter
//     (a moving average about half a dit long, retuned as the speed
//     changes). This is the best linear detector for rectangular keying
//     in white noise. Phase changes between blocks drive a fine AFC.
//  3. Adaptive threshold. Mark and noise levels are percentiles of the
//     last few seconds of envelope, so fading and volume changes do not
//     matter. A squelch holds output until the signal stands clear of
//     the noise; hysteresis and edge interpolation keep timing clean.
//  4. Deglitching. Marks and gaps shorter than a third of a dit are
//     merged away before timing sees them.
//  5. Timing. Mark lengths are clustered into dits and dahs, gap lengths
//     into element, character and word gaps, so speed, weighting and
//     Farnsworth spacing are learned from the signal itself. Characters
//     are only classified once complete, using the latest estimates.
#pragma once

#include <cmath>
#include <complex>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace morse {

// Turns mark and gap durations into text, learning the sender's timing.
class CwTiming {
public:
    CwTiming() { reset(); }
    void reset(double wpm = 20.0);

    // A finished mark (key down) of `ms`.
    void mark(double ms);
    // The current gap has lasted `ms` so far. Finishes a character or a
    // word when the gap gets long enough.
    void gap(double ms);
    // The gap ended (a new mark started) after `ms`.
    void gap_end(double ms);

    std::string take();
    double dit_ms() const { return dit_; }
    // Speed from a dit plus the gap after it (two units), which does not
    // depend on where the detector puts the edges.
    double wpm() const { return 2400.0 / (dit_ + elem_gap_); }
    // Dots and dashes of the character in progress.
    std::string pending_pattern() const;

private:
    void live_gap(double ms);
    void become_confident();
    void update_mark_clusters();
    void update_gap_clusters();
    void finish_char();
    double dah_threshold() const { return std::sqrt(dit_ * dah_); }
    double char_threshold() const;
    double word_threshold() const;

    double dit_ = 60, dah_ = 180;
    double char_gap_ = 180, word_gap_ = 420, elem_gap_ = 60;
    bool gaps_learned_ = false, two_gap_clusters_ = false;
    std::deque<double> marks_, gaps_;  // recent history
    std::vector<double> pending_;      // marks of the current character
    bool char_done_ = true, word_done_ = true;
    std::string out_;
    // Until the speed is known, events are held and decoded together once
    // it is, so the first characters come out right.
    bool confident_ = false;
    std::vector<std::pair<bool, double>> held_;  // (is_mark, ms)
};

struct CwStatus {
    double freq_hz = 0;   // tone being decoded
    double wpm = 0;       // speed estimate
    double snr_db = 0;    // mark level over noise, in the detector
    bool mark = false;    // key down right now
    bool locked = false;  // a tone is locked (auto) or tuned (manual)
    bool manual = false;
    bool squelched = true;
    std::string pattern;  // character in progress
};

class CwDecoder {
public:
    explicit CwDecoder(int sample_rate);

    // Feed audio. Thread-safe against the getters below.
    void process(const float *x, size_t n);

    std::string take_text();
    CwStatus status() const;
    // Spectrum of the CW band in dB (peak hold), lowest to highest.
    void spectrum(std::vector<float> &db, double &lo_hz, double &hi_hz) const;

    // Manual tuning; hz <= 0 returns to automatic.
    void set_manual_freq(double hz);
    // Squelch: how far (dB) marks must stand above the noise.
    void set_squelch_db(double db) { squelch_db_ = db; }
    double squelch_db() const { return squelch_db_; }
    void set_band(double lo_hz, double hi_hz);
    void reset();

    int work_rate() const { return rate_; }

    // p99 / p10 of a Rayleigh envelope (noise alone), in dB. Subtracted so
    // the reported SNR reads about 0 dB with no signal.
    static constexpr double kNoiseRatioDb = 16.4;
    // Speed assumed before any is learned. On the fast side, so the
    // matched filter starts short enough not to blur fast dits together.
    static constexpr double kStartWpm = 30.0;
    static constexpr double kDefaultSquelchDb = 4.0;
    // The threshold's top never sinks below this many times the noise
    // level (p10), so noise peaks in long gaps do not key it.
    static constexpr float kFloorRatio = 8.0f;

private:
    void push_sample(float s);
    void spectrum_frame();
    void block(std::complex<float> z);
    void update_levels();
    void detect(float env);
    void edge(bool on, double t_blocks);
    void retune(double hz);
    void demod(float s);
    void reset_detector();

    // Input decimation (to 8 kHz when the rate is a multiple of it).
    int in_rate_;
    int decim_ = 1;
    std::vector<float> fir_, fir_hist_;
    size_t fir_pos_ = 0;
    int decim_phase_ = 0;

    int rate_;
    // Tone finder
    int fft_n_ = 1024, hop_ = 256;
    std::vector<float> ring_;
    std::vector<float> lookback_;  // last 2 s, replayed when a tone is found
    size_t lookback_pos_ = 0;
    bool replaying_ = false;
    size_t ring_pos_ = 0;
    int hop_count_ = 0;
    std::vector<float> window_;
    std::vector<float> hold_, avg_;
    int lo_bin_ = 0, hi_bin_ = 0;
    int cand_bin_ = -1, cand_count_ = 0;
    int rival_count_ = 0;

    // Detector
    double f0_ = 600;
    bool locked_ = false, manual_ = false;
    double phase_ = 0, dphase_ = 0;
    std::complex<double> acc_{0, 0};
    int acc_n_ = 0;
    int block_len_ = 32;  // samples in 4 ms
    std::deque<std::complex<float>> zhist_;
    std::complex<float> zsum_{0, 0};
    int match_len_ = 8;
    int resum_ = 0;
    std::complex<float> prev_z_{0, 0};
    std::complex<double> afc_acc_{0, 0};
    int afc_n_ = 0;

    // Levels and edges
    std::deque<float> env_hist_;
    float prev_env_ = 0;
    float lo_ = 0, hi_ = 0;
    float peak_ = 0;  // mark level follower, for fading
    int level_count_ = 0;
    bool on_ = false;
    double t_ = 0;  // time in blocks
    double cand_start_ = 0;
    bool confirmed_ = false;
    // Deglitching: a mark is held until the gap after it is long enough.
    bool have_mark_ = false;
    double mark_start_ = 0, mark_end_ = 0;
    double last_mark_end_ = -1;  // committed mark end, for gap timing
    double squelch_db_ = kDefaultSquelchDb;
    bool squelched_ = true;

    CwTiming timing_;

    mutable std::mutex mu_;
    std::string text_;
    CwStatus status_;
    std::vector<float> spec_db_;
};

}  // namespace morse
