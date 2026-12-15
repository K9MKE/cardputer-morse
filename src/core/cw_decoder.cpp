// SPDX-License-Identifier: GPL-3.0-or-later
#include "cw_decoder.h"

#include <algorithm>
#include <cmath>

#include "morse_table.h"

namespace morse {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kBlockMs = 4.0;

// Geometric mean, for durations (they spread multiplicatively).
double geomean(const std::vector<double> &v) {
    if (v.empty()) return 0;
    double s = 0;
    for (double x : v) s += std::log(std::max(x, 1e-3));
    return std::exp(s / static_cast<double>(v.size()));
}

// Two clusters of positive values, split in the log domain.
// Returns false if they do not separate by at least `min_ratio`.
bool two_means(const std::vector<double> &v, double min_ratio, double &lo, double &hi) {
    if (v.size() < 2) return false;
    lo = *std::min_element(v.begin(), v.end());
    hi = *std::max_element(v.begin(), v.end());
    if (hi < lo * min_ratio) return false;
    for (int it = 0; it < 8; ++it) {
        const double cut = std::sqrt(lo * hi);
        std::vector<double> a, b;
        for (double x : v) (x < cut ? a : b).push_back(x);
        if (a.empty() || b.empty()) return false;
        lo = geomean(a);
        hi = geomean(b);
    }
    return hi >= lo * min_ratio;
}

void fft(std::vector<std::complex<float>> &a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2 * kPi / static_cast<double>(len);
        const std::complex<float> wl(static_cast<float>(std::cos(ang)), static_cast<float>(std::sin(ang)));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> w(1, 0);
            for (size_t k = 0; k < len / 2; ++k) {
                const auto u = a[i + k];
                const auto v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

}  // namespace

// ================================================================ timing
void CwTiming::reset(double wpm) {
    dit_ = 1200.0 / wpm;
    dah_ = 3 * dit_;
    char_gap_ = 3 * dit_;
    word_gap_ = 7 * dit_;
    elem_gap_ = dit_;
    gaps_learned_ = false;
    two_gap_clusters_ = false;
    marks_.clear();
    gaps_.clear();
    pending_.clear();
    char_done_ = true;
    word_done_ = true;
    out_.clear();
    confident_ = false;
    held_.clear();
}

void CwTiming::become_confident() {
    confident_ = true;
    auto held = std::move(held_);
    held_.clear();
    for (const auto &[is_mark, ms] : held) {
        if (is_mark) {
            pending_.push_back(ms);
            char_done_ = word_done_ = false;
        } else {
            live_gap(ms);
        }
    }
}

void CwTiming::mark(double ms) {
    // A very long mark is a carrier or a tuning signal, not Morse.
    if (ms > 1500 && ms > 6 * dah_) return;
    marks_.push_back(ms);
    while (marks_.size() > 24) marks_.pop_front();
    update_mark_clusters();
    if (!confident_) {
        held_.emplace_back(true, ms);
        // Confident once both dits and dahs have been seen a few times.
        double lo, hi;
        std::vector<double> v(marks_.begin(), marks_.end());
        if (marks_.size() >= 8 && two_means(v, 1.8, lo, hi)) become_confident();
        return;
    }
    pending_.push_back(ms);
    char_done_ = false;
    word_done_ = false;
}

void CwTiming::update_mark_clusters() {
    std::vector<double> v(marks_.begin(), marks_.end());
    double lo, hi;
    if (two_means(v, 1.8, lo, hi)) {
        dit_ = lo;
        dah_ = hi;
    } else {
        // Only one kind of element lately (EEEE, TTTT, or one mark so far):
        // decide which by the current estimates.
        std::vector<double> recent(v.end() - std::min<size_t>(v.size(), 6), v.end());
        const double m = geomean(recent);
        if (m < dah_threshold()) {
            dah_ = dah_ / dit_ * m;
            dit_ = m;
        } else {
            dit_ = dit_ / dah_ * m;
            dah_ = m;
        }
    }
    dit_ = std::clamp(dit_, 15.0, 600.0);
    dah_ = std::clamp(dah_, 1.8 * dit_, 6.0 * dit_);
}

void CwTiming::gap_end(double ms) {
    if (!confident_) held_.emplace_back(false, ms);
    gaps_.push_back(ms);
    while (gaps_.size() > 40) gaps_.pop_front();
    update_gap_clusters();
}

void CwTiming::update_gap_clusters() {
    std::vector<double> elem, longer;
    for (double g : gaps_) (g < 2.0 * dit_ ? elem : longer).push_back(g);
    elem_gap_ = elem.empty() ? dit_ : geomean(elem);
    if (longer.size() < 3) return;
    double lo, hi;
    if (two_means(longer, 1.7, lo, hi)) {
        char_gap_ = lo;
        word_gap_ = hi;
        two_gap_clusters_ = true;
    } else {
        // One kind: in running text these are the character gaps.
        char_gap_ = geomean(longer);
        word_gap_ = char_gap_ * 7.0 / 3.0;
        two_gap_clusters_ = false;
    }
    gaps_learned_ = true;
}

double CwTiming::char_threshold() const {
    if (!gaps_learned_) return 2.0 * dit_;
    return std::clamp(std::sqrt(elem_gap_ * char_gap_), 1.6 * dit_, 2.6 * dit_);
}

double CwTiming::word_threshold() const {
    if (!gaps_learned_) return 5.0 * dit_;
    const double t = two_gap_clusters_ ? std::sqrt(char_gap_ * word_gap_) : char_gap_ * 1.6;
    return std::max(t, 4.0 * dit_);
}

void CwTiming::gap(double ms) {
    if (!confident_) {
        // A long pause with marks held: decode them with what we know.
        if (!held_.empty() && ms > 2000 && ms > 10 * dit_) {
            become_confident();
            live_gap(ms);
        }
        return;
    }
    live_gap(ms);
}

void CwTiming::live_gap(double ms) {
    if (!char_done_ && ms > char_threshold()) finish_char();
    if (char_done_ && !word_done_ && ms > word_threshold()) {
        out_ += ' ';
        word_done_ = true;
    }
}

std::string CwTiming::pending_pattern() const {
    std::string p;
    for (double m : pending_) p += m < dah_threshold() ? '.' : '-';
    return p;
}

void CwTiming::finish_char() {
    const std::string p = pending_pattern();
    pending_.clear();
    char_done_ = true;
    if (p.empty()) return;
    const Code *c = code_for_pattern(p);
    out_ += c ? c->symbol : "*";
}

std::string CwTiming::take() {
    std::string s;
    s.swap(out_);
    return s;
}

// ================================================================ decoder
CwDecoder::CwDecoder(int sample_rate) : in_rate_(sample_rate) {
    if (in_rate_ > 8000 && in_rate_ % 8000 == 0) {
        decim_ = in_rate_ / 8000;
        rate_ = 8000;
        // Windowed-sinc low-pass at 3.4 kHz before decimating.
        const int taps = 16 * decim_ + 1;
        fir_.resize(taps);
        const double fc = 3400.0 / in_rate_;
        double sum = 0;
        for (int i = 0; i < taps; ++i) {
            const double m = i - (taps - 1) / 2.0;
            const double sinc = m == 0 ? 2 * fc : std::sin(2 * kPi * fc * m) / (kPi * m);
            const double w = 0.42 - 0.5 * std::cos(2 * kPi * i / (taps - 1)) + 0.08 * std::cos(4 * kPi * i / (taps - 1));
            fir_[i] = static_cast<float>(sinc * w);
            sum += fir_[i];
        }
        for (auto &f : fir_) f = static_cast<float>(f / sum);
        fir_hist_.assign(taps, 0.0f);
    } else {
        rate_ = in_rate_;
    }
    fft_n_ = 256;
    while (fft_n_ < rate_ / 8) fft_n_ <<= 1;
    hop_ = fft_n_ / 4;
    block_len_ = std::max(1, static_cast<int>(std::lround(rate_ * kBlockMs / 1000.0)));
    ring_.assign(fft_n_, 0.0f);
    lookback_.assign(static_cast<size_t>(rate_) * 2, 0.0f);
    window_.resize(fft_n_);
    for (int i = 0; i < fft_n_; ++i) window_[i] = static_cast<float>(0.5 - 0.5 * std::cos(2 * kPi * i / fft_n_));
    hold_.assign(fft_n_ / 2, 0.0f);
    avg_.assign(fft_n_ / 2, 0.0f);
    set_band(300, 1200);
    reset();
}

void CwDecoder::set_band(double lo_hz, double hi_hz) {
    const double bin = static_cast<double>(rate_) / fft_n_;
    lo_bin_ = std::max(1, static_cast<int>(lo_hz / bin));
    hi_bin_ = std::min(fft_n_ / 2 - 2, static_cast<int>(hi_hz / bin));
}

void CwDecoder::reset() {
    timing_.reset(kStartWpm);
    std::fill(hold_.begin(), hold_.end(), 0.0f);
    std::fill(avg_.begin(), avg_.end(), 0.0f);
    cand_bin_ = -1;
    cand_count_ = rival_count_ = 0;
    if (!manual_) locked_ = false;
    reset_detector();
    std::lock_guard<std::mutex> lk(mu_);
    text_.clear();
}

void CwDecoder::reset_detector() {
    timing_.reset(timing_.wpm());
    acc_ = {0, 0};
    acc_n_ = 0;
    zhist_.clear();
    zsum_ = {0, 0};
    env_hist_.clear();
    on_ = false;
    have_mark_ = false;
    confirmed_ = false;
    last_mark_end_ = -1;
    squelched_ = true;
    lo_ = hi_ = peak_ = 0;
    prev_env_ = 0;
    level_count_ = 0;
    afc_acc_ = {0, 0};
    afc_n_ = 0;
}

void CwDecoder::set_manual_freq(double hz) {
    if (hz <= 0) {
        manual_ = false;
        locked_ = false;
        cand_count_ = 0;
        return;
    }
    manual_ = true;
    retune(hz);
}

void CwDecoder::retune(double hz) {
    f0_ = hz;
    dphase_ = 2 * kPi * hz / rate_;
    locked_ = true;
    rival_count_ = 0;
}

void CwDecoder::process(const float *x, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        if (decim_ == 1) {
            push_sample(x[i]);
            continue;
        }
        fir_hist_[fir_pos_] = x[i];
        fir_pos_ = (fir_pos_ + 1) % fir_hist_.size();
        if (++decim_phase_ < decim_) continue;
        decim_phase_ = 0;
        float acc = 0;
        size_t k = fir_pos_;
        for (float c : fir_) {
            acc += c * fir_hist_[k];
            if (++k == fir_hist_.size()) k = 0;
        }
        push_sample(acc);
    }
    std::string t = timing_.take();
    CwStatus st;
    st.freq_hz = f0_;
    st.wpm = timing_.wpm();
    const double ratio = lo_ > 0 ? hi_ / lo_ : 1.0;
    st.snr_db = std::max(0.0, 20 * std::log10(std::max(ratio, 1e-9)) - kNoiseRatioDb);
    st.mark = on_ && confirmed_;
    st.locked = locked_;
    st.manual = manual_;
    st.squelched = squelched_;
    st.pattern = timing_.pending_pattern();
    std::lock_guard<std::mutex> lk(mu_);
    text_ += t;
    status_ = st;
}

void CwDecoder::push_sample(float s) {
    ring_[ring_pos_] = s;
    ring_pos_ = (ring_pos_ + 1) % ring_.size();
    lookback_[lookback_pos_] = s;
    lookback_pos_ = (lookback_pos_ + 1) % lookback_.size();
    demod(s);
    if (++hop_count_ >= hop_) {
        hop_count_ = 0;
        const bool was = locked_;
        const double f = f0_;
        spectrum_frame();
        if (locked_ && (!was || f != f0_) && !manual_) {
            // Just found the tone: run the last two seconds again at the new
            // frequency, so the start of the transmission is not lost.
            reset_detector();
            for (size_t i = 0; i < lookback_.size(); ++i) demod(lookback_[(lookback_pos_ + i) % lookback_.size()]);
        }
    }
}

void CwDecoder::demod(float s) {
    // Mix to baseband at the tone frequency and integrate over a block.
    phase_ += dphase_;
    if (phase_ > 2 * kPi) phase_ -= 2 * kPi;
    acc_ += std::complex<double>(s * std::cos(phase_), -s * std::sin(phase_));
    if (++acc_n_ >= block_len_) {
        block(std::complex<float>(acc_ / static_cast<double>(acc_n_)));
        acc_ = {0, 0};
        acc_n_ = 0;
    }
}

void CwDecoder::spectrum_frame() {
    std::vector<std::complex<float>> a(fft_n_);
    for (int i = 0; i < fft_n_; ++i) {
        a[i] = ring_[(ring_pos_ + i) % ring_.size()] * window_[i];
    }
    fft(a);
    std::vector<float> band;
    for (int b = lo_bin_; b <= hi_bin_; ++b) {
        const float p = std::norm(a[b]);
        hold_[b] = std::max(p, hold_[b] * 0.92f);
        avg_[b] = avg_[b] * 0.95f + p * 0.05f;
        band.push_back(avg_[b]);
    }
    std::nth_element(band.begin(), band.begin() + band.size() / 2, band.end());
    const float noise = std::max(band[band.size() / 2], 1e-12f);

    int best = lo_bin_;
    for (int b = lo_bin_; b <= hi_bin_; ++b) {
        if (hold_[b] > hold_[best]) best = b;
    }
    const double bin_hz = static_cast<double>(rate_) / fft_n_;
    auto interp = [&](int b) {
        const double l = std::log(hold_[b - 1] + 1e-12), c = std::log(hold_[b] + 1e-12),
                     r = std::log(hold_[b + 1] + 1e-12);
        const double d = l - 2 * c + r;
        const double off = d < 0 ? std::clamp(0.5 * (l - r) / d, -0.5, 0.5) : 0.0;
        return (b + off) * bin_hz;
    };

    if (!manual_) {
        const bool strong = hold_[best] > noise * 30.0f;  // about 15 dB in a 8 Hz bin
        if (!locked_) {
            if (strong && cand_bin_ >= 0 && std::abs(best - cand_bin_) <= 2) {
                if (++cand_count_ >= 4) retune(interp(best));
            } else {
                cand_bin_ = strong ? best : -1;
                cand_count_ = strong ? 1 : 0;
            }
        } else {
            // Move to a clearly stronger tone elsewhere if it persists.
            const int cur = static_cast<int>(std::lround(f0_ / bin_hz));
            float here = 0;
            for (int b = std::max(lo_bin_, cur - 2); b <= std::min(hi_bin_, cur + 2); ++b) here = std::max(here, hold_[b]);
            if (strong && std::abs(best - cur) > 3 && hold_[best] > here * 4.0f) {
                if (++rival_count_ >= 30) {
                    retune(interp(best));
                    timing_.reset(timing_.wpm());
                }
            } else {
                rival_count_ = 0;
            }
        }
    }

    std::vector<float> db;
    db.reserve(hi_bin_ - lo_bin_ + 1);
    for (int b = lo_bin_; b <= hi_bin_; ++b) db.push_back(10.0f * std::log10(hold_[b] / noise + 1e-12f));
    std::lock_guard<std::mutex> lk(mu_);
    spec_db_.swap(db);
}

void CwDecoder::block(std::complex<float> z) {
    // Matched filter: a moving average about half a dit long.
    zhist_.push_back(z);
    while (zhist_.size() > 64) zhist_.pop_front();
    if (++resum_ >= 500) {
        resum_ = 0;
        zsum_ = {0, 0};
        const size_t n = std::min<size_t>(zhist_.size(), match_len_);
        for (size_t i = zhist_.size() - n; i < zhist_.size(); ++i) zsum_ += zhist_[i];
    } else {
        zsum_ += z;
        if (zhist_.size() > static_cast<size_t>(match_len_)) zsum_ -= zhist_[zhist_.size() - 1 - match_len_];
    }
    const float env = std::abs(zsum_) / static_cast<float>(match_len_);
    // Mark level follower: rises at once, falls over about ten dits, so
    // the threshold follows fading.
    peak_ = env > peak_ ? env : peak_ * static_cast<float>(std::exp(-kBlockMs / (10 * timing_.dit_ms())));

    // Fine AFC from the phase advance between blocks during marks.
    if (!manual_ && locked_ && on_ && confirmed_ && !squelched_) {
        afc_acc_ += std::complex<double>(z * std::conj(prev_z_));
        if (++afc_n_ >= 25) {
            const double err = std::arg(afc_acc_) / (2 * kPi * kBlockMs / 1000.0);
            if (std::abs(err) < 60) {
                f0_ += std::clamp(0.4 * err, -10.0, 10.0);
                dphase_ = 2 * kPi * f0_ / rate_;
            }
            afc_acc_ = {0, 0};
            afc_n_ = 0;
        }
    } else {
        afc_acc_ = {0, 0};
        afc_n_ = 0;
    }
    prev_z_ = z;

    env_hist_.push_back(env);
    while (env_hist_.size() > 2000) env_hist_.pop_front();  // 8 s
    if (++level_count_ >= 5) {
        level_count_ = 0;
        const bool was_squelched = squelched_;
        update_levels();
        if (was_squelched && !squelched_) {
            // The signal just rose out of the noise. Look again at the last
            // second, so the marks that opened the squelch are not lost.
            const size_t n = env_hist_.size();
            const size_t k = std::min<size_t>(n - 1, 250);
            t_ -= static_cast<double>(k);
            prev_env_ = n > k + 1 ? env_hist_[n - 2 - k] : 0.0f;
            peak_ = 0;
            for (size_t i = n - 1 - k; i < n; ++i) peak_ = std::max(peak_, env_hist_[i]);
            for (size_t i = n - 1 - k; i < n - 1; ++i) detect(env_hist_[i]);
        }
    }
    detect(env);
}

void CwDecoder::detect(float env) {
    const double glitch = std::max(12.0, 0.3 * timing_.dit_ms()) / kBlockMs;
    if (lo_ > 0 && !squelched_) {
        // Between the noise and the local mark level; never so close to the
        // noise that noise peaks key it.
        const float top = std::max(std::min(peak_, hi_), lo_ * kFloorRatio);
        const float span = top - lo_;
        const float mid = lo_ + 0.5f * span;
        const float t_on = lo_ + 0.55f * span, t_off = lo_ + 0.45f * span;
        auto cross = [&]() {
            const float d = env - prev_env_;
            const double f = std::abs(d) > 1e-12f ? (mid - prev_env_) / d : 1.0;
            return t_ - 1 + std::clamp(f, 0.0, 1.0);
        };
        if (!on_ && env > t_on) edge(true, cross());
        else if (on_ && env < t_off) edge(false, cross());
    } else if (on_) {
        edge(false, t_);
    }

    if (on_ && !confirmed_ && t_ - cand_start_ >= glitch) {
        // A real mark: commit the one before it and the gap between.
        if (have_mark_) {
            timing_.mark((mark_end_ - mark_start_) * kBlockMs);
            last_mark_end_ = mark_end_;
            have_mark_ = false;
        }
        if (last_mark_end_ >= 0) timing_.gap_end((cand_start_ - last_mark_end_) * kBlockMs);
        mark_start_ = cand_start_;
        confirmed_ = true;
    }
    if (!on_) {
        if (have_mark_ && t_ - mark_end_ >= glitch) {
            timing_.mark((mark_end_ - mark_start_) * kBlockMs);
            last_mark_end_ = mark_end_;
            have_mark_ = false;
        }
        if (!have_mark_ && last_mark_end_ >= 0) timing_.gap((t_ - last_mark_end_) * kBlockMs);
    }

    prev_env_ = env;
    t_ += 1;
}

void CwDecoder::edge(bool on, double tc) {
    const double glitch = std::max(12.0, 0.3 * timing_.dit_ms()) / kBlockMs;
    if (on) {
        on_ = true;
        if (have_mark_ && tc - mark_end_ < glitch) {
            // A dropout inside a mark: carry on with the same mark.
            have_mark_ = false;
            confirmed_ = true;
            return;
        }
        cand_start_ = tc;
        confirmed_ = false;
    } else {
        on_ = false;
        if (confirmed_) {
            have_mark_ = true;
            mark_end_ = tc;
        }
        // An unconfirmed mark was a noise spike: drop it.
        confirmed_ = false;
    }
}

void CwDecoder::update_levels() {
    if (env_hist_.size() < 50) return;
    std::vector<float> v(env_hist_.begin(), env_hist_.end());
    const size_t i_lo = v.size() / 10, i_hi = v.size() * 99 / 100;
    std::nth_element(v.begin(), v.begin() + i_lo, v.end());
    lo_ = v[i_lo];
    std::nth_element(v.begin(), v.begin() + i_hi, v.end());
    hi_ = v[i_hi];
    const double snr = lo_ > 0 ? 20 * std::log10(hi_ / lo_) - kNoiseRatioDb : 0;
    if (squelched_ && snr >= squelch_db_) squelched_ = false;
    if (!squelched_ && snr < squelch_db_ - 2) squelched_ = true;
    if (!locked_) squelched_ = true;

    // Retune the matched filter to the speed.
    const int m = std::clamp(static_cast<int>(std::lround(0.5 * timing_.dit_ms() / kBlockMs)), 1, 30);
    if (m != match_len_) {
        match_len_ = m;
        resum_ = 499;  // recompute the sum on the next block
    }
}

std::string CwDecoder::take_text() {
    std::lock_guard<std::mutex> lk(mu_);
    std::string s;
    s.swap(text_);
    return s;
}

CwStatus CwDecoder::status() const {
    std::lock_guard<std::mutex> lk(mu_);
    return status_;
}

void CwDecoder::spectrum(std::vector<float> &db, double &lo_hz, double &hi_hz) const {
    const double bin = static_cast<double>(rate_) / fft_n_;
    std::lock_guard<std::mutex> lk(mu_);
    db = spec_db_;
    lo_hz = lo_bin_ * bin;
    hi_hz = hi_bin_ * bin;
}

}  // namespace morse
