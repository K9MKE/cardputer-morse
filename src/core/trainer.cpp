// SPDX-License-Identifier: GPL-3.0-or-later
#include "trainer.h"

#include <algorithm>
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

std::string Picker::pick(const std::vector<std::string> &pool, const Progress *progress,
                         const std::string &avoid) {
    if (pool.empty()) return "";
    if (pool.size() == 1) return pool[0];
    std::vector<double> w;
    w.reserve(pool.size());
    for (const auto &sym : pool) {
        double x = progress ? pick_weight(progress->get(sym)) : 1.0;
        if (sym == avoid) x *= 0.1;
        w.push_back(x);
    }
    std::discrete_distribution<size_t> d(w.begin(), w.end());
    return pool[d(rng_)];
}

std::string Picker::group(const std::vector<std::string> &pool, int n, const Progress *progress) {
    std::string out, last;
    for (int i = 0; i < n; ++i) {
        last = pick(pool, progress, last);
        out += last;
    }
    return out;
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
