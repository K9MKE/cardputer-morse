// SPDX-License-Identifier: GPL-3.0-or-later
#include "trainer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <sys/stat.h>

#include "morse_table.h"

namespace morse {

void Progress::record(const std::string &symbol, bool correct, double response_ms) {
    CharStat &s = stats_[symbol];
    ++s.attempts;
    if (correct) {
        ++s.correct;
        // Moving average that settles after ~10 answers. Untimed answers
        // (copy practice) pass 0 and leave it alone.
        if (response_ms > 0) s.avg_ms = s.avg_ms <= 0 ? response_ms : 0.8 * s.avg_ms + 0.2 * response_ms;
    }
}

const CharStat *Progress::get(const std::string &symbol) const {
    auto it = stats_.find(symbol);
    return it == stats_.end() ? nullptr : &it->second;
}

// File format, one character per line: "<symbol> <attempts> <correct> <avg_ms>".
// Symbols never contain spaces.
bool Progress::load(const std::string &path) {
    std::ifstream f(path);
    if (!f) return false;
    std::string line;
    while (std::getline(f, line)) {
        std::istringstream ss(line);
        std::string sym;
        CharStat s;
        if (ss >> sym >> s.attempts >> s.correct >> s.avg_ms) stats_[sym] = s;
    }
    return true;
}

bool Progress::save(const std::string &path) const {
    for (size_t p = path.find('/', 1); p != std::string::npos; p = path.find('/', p + 1)) {
        mkdir(path.substr(0, p).c_str(), 0755);
    }
    const std::string tmp = path + ".tmp";
    {
        std::ofstream f(tmp);
        if (!f) return false;
        for (const auto &[sym, s] : stats_) {
            f << sym << ' ' << s.attempts << ' ' << s.correct << ' ' << static_cast<int>(s.avg_ms) << '\n';
        }
        if (!f) return false;
    }
    return std::rename(tmp.c_str(), path.c_str()) == 0;
}

std::string Progress::default_path() {
    const char *xdg = std::getenv("XDG_CONFIG_HOME");
    std::string base;
    if (xdg && *xdg) {
        base = xdg;
    } else {
        const char *home = std::getenv("HOME");
        base = std::string(home && *home ? home : "/tmp") + "/.config";
    }
    return base + "/cardputer-morse/progress.txt";
}

double pick_weight(const CharStat *s) {
    if (!s || s->attempts < 5) return 4.0;  // new: show it often
    const double miss = 1.0 - s->accuracy();
    const double slow = std::clamp((s->avg_ms - 600.0) / 600.0, 0.0, 3.0);
    return 1.0 + 6.0 * miss + slow;
}

void Picker::refill(const std::vector<std::string> &pool, const Progress *progress) {
    bag_.clear();
    // Two copies of an ordinary item, more of a weak or new one. With
    // adaptive weights of 1 to 10 this keeps the bag small enough to cycle
    // often, so the weights track progress.
    for (const auto &sym : pool) {
        int copies = 2;
        if (progress) copies = std::clamp(static_cast<int>(std::lround(pick_weight(progress->get(sym)) * 1.5)), 2, 12);
        for (int i = 0; i < copies; ++i) bag_.push_back(sym);
    }
    std::shuffle(bag_.begin(), bag_.end(), rng_);
}

std::string Picker::pick(const std::vector<std::string> &pool, const Progress *progress) {
    if (pool.empty()) return "";
    if (pool.size() == 1) return pool[0];
    if (pool != bag_pool_) {
        bag_pool_ = pool;
        bag_.clear();
        recent_.clear();
    }
    if (bag_.empty()) refill(pool, progress);

    // Take from the back, but not a fourth of the same in a row.
    size_t i = bag_.size() - 1;
    const bool three = recent_.size() >= 3 && recent_[0] == recent_[1] && recent_[1] == recent_[2];
    if (three && bag_[i] == recent_.back()) {
        for (size_t j = 0; j < bag_.size(); ++j) {
            if (bag_[j] != recent_.back()) {
                i = j;
                break;
            }
        }
    }
    std::string out = bag_[i];
    bag_.erase(bag_.begin() + static_cast<long>(i));
    recent_.push_back(out);
    if (recent_.size() > 3) recent_.erase(recent_.begin());
    return out;
}

std::string Picker::group(const std::vector<std::string> &pool, int n, const Progress *progress) {
    std::string out;
    for (int i = 0; i < n; ++i) out += pick(pool, progress);
    return out;
}

void SessionTracker::record(const std::string &symbol, bool correct) {
    auto &s = stats_[symbol];
    ++s.attempts;
    if (correct) ++s.correct;
}

std::vector<std::string> SessionTracker::struggling(int min_misses, double below, size_t max) const {
    std::vector<std::pair<int, std::string>> v;
    for (const auto &[sym, s] : stats_) {
        const int misses = s.attempts - s.correct;
        if (misses >= min_misses && s.accuracy() < below) v.push_back({misses, sym});
    }
    std::stable_sort(v.begin(), v.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    std::vector<std::string> out;
    for (const auto &p : v) {
        if (out.size() >= max) break;
        out.push_back(p.second);
    }
    return out;
}

std::vector<std::string> weak_symbols(const Progress &progress, const std::vector<std::string> &pool, size_t max) {
    std::vector<std::pair<double, std::string>> v;
    for (const auto &sym : pool) {
        const CharStat *s = progress.get(sym);
        if (!s || s->attempts < 5) continue;
        if (s->accuracy() < 0.85 || s->avg_ms > 1500.0) v.push_back({pick_weight(s), sym});
    }
    std::stable_sort(v.begin(), v.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    std::vector<std::string> out;
    for (const auto &p : v) {
        if (out.size() >= max) break;
        out.push_back(p.second);
    }
    return out;
}

std::vector<std::string> focus_pool(std::vector<std::string> weak, const std::vector<std::string> &fallback,
                                    const Progress &progress) {
    if (weak.size() >= 2) return weak;
    std::vector<std::pair<double, std::string>> others;
    for (const auto &sym : fallback) {
        if (std::find(weak.begin(), weak.end(), sym) == weak.end()) others.push_back({pick_weight(progress.get(sym)), sym});
    }
    std::stable_sort(others.begin(), others.end(), [](const auto &a, const auto &b) { return a.first > b.first; });
    for (const auto &o : others) {
        if (weak.size() >= 2) break;
        weak.push_back(o.second);
    }
    return weak;
}

bool koch_lesson_passed(const SessionScore &s, int pass_percent, int min_attempts) {
    return s.attempts >= min_attempts && s.percent() >= pass_percent;
}

std::vector<bool> compare_copy(const std::vector<std::string> &sent, const std::string &typed) {
    const auto got = tokenize(typed);
    std::vector<bool> ok(sent.size(), false);
    for (size_t i = 0; i < sent.size() && i < got.size(); ++i) ok[i] = sent[i] == got[i];
    return ok;
}

}  // namespace morse
