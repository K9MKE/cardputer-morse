// SPDX-License-Identifier: GPL-3.0-or-later
// Training logic shared by the drill screens: per-character statistics,
// adaptive choice of the next character, and Koch lesson progress.
#pragma once

#include <map>
#include <random>
#include <string>
#include <vector>

namespace morse {

struct CharStat {
    int attempts = 0;
    int correct = 0;
    double avg_ms = 0.0;  // average response time of correct answers

    double accuracy() const { return attempts ? static_cast<double>(correct) / attempts : 0.0; }
};

// Long-term statistics for every character, saved between sessions.
class Progress {
public:
    void record(const std::string &symbol, bool correct, double response_ms);
    const CharStat *get(const std::string &symbol) const;
    const std::map<std::string, CharStat> &all() const { return stats_; }
    void clear() { stats_.clear(); }

    bool load(const std::string &path);
    bool save(const std::string &path) const;
    static std::string default_path();

private:
    std::map<std::string, CharStat> stats_;
};

// How likely a character is to be chosen: higher for characters that are
// new, often missed, or slow to recognise.
double pick_weight(const CharStat *s);

class Picker {
public:
    explicit Picker(unsigned seed = std::random_device{}()) : rng_(seed) {}

    // Choose from `pool`, weighted by `progress` (adaptive) or uniformly.
    // Avoids repeating `avoid` when the pool has other choices.
    std::string pick(const std::vector<std::string> &pool, const Progress *progress,
                     const std::string &avoid = "");

    // A random group of `n` symbols from `pool`.
    std::string group(const std::vector<std::string> &pool, int n, const Progress *progress);

    std::mt19937 &rng() { return rng_; }

private:
    std::mt19937 rng_;
};

// Score for one session.
struct SessionScore {
    int attempts = 0;
    int correct = 0;
    double total_ms = 0.0;

    void add(bool ok, double ms) {
        ++attempts;
        if (ok) {
            ++correct;
            total_ms += ms;
        }
    }
    int percent() const { return attempts ? (100 * correct + attempts / 2) / attempts : 0; }
    double avg_ms() const { return correct ? total_ms / correct : 0.0; }
};

// True once a Koch session has enough answers at the pass mark to move on.
bool koch_lesson_passed(const SessionScore &s, int pass_percent, int min_attempts = 25);

// Compare a copied group with what was sent, character by character.
// Returns one flag per sent symbol.
std::vector<bool> compare_copy(const std::vector<std::string> &sent, const std::string &typed);

}  // namespace morse
