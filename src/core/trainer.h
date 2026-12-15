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

// Draws from a shuffled bag so every item comes up about equally often
// (or in proportion to its adaptive weight), in random order. Repeats can
// happen, as in real copy, but never more than three in a row.
class Picker {
public:
    explicit Picker(unsigned seed = std::random_device{}()) : rng_(seed) {}

    // Next item from `pool`, weighted by `progress` (adaptive) or uniform.
    std::string pick(const std::vector<std::string> &pool, const Progress *progress);

    // A random group of `n` symbols from `pool`.
    std::string group(const std::vector<std::string> &pool, int n, const Progress *progress);

    std::mt19937 &rng() { return rng_; }

private:
    void refill(const std::vector<std::string> &pool, const Progress *progress);

    std::mt19937 rng_;
    std::vector<std::string> bag_pool_;  // the pool the bag was filled from
    std::vector<std::string> bag_;
    std::vector<std::string> recent_;    // last few picks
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

// Per-character results within one session, for spotting the characters
// someone is struggling with right now.
class SessionTracker {
public:
    void record(const std::string &symbol, bool correct);
    // Characters with at least `min_misses` misses and session accuracy
    // below `below`, most missed first, at most `max`.
    std::vector<std::string> struggling(int min_misses = 2, double below = 0.8, size_t max = 4) const;
    // Forget the misses so the same offer is not made again at once.
    void clear() { stats_.clear(); }

private:
    std::map<std::string, CharStat> stats_;
};

// Characters from `pool` that long-term progress marks as weak (missed
// often or slow), weakest first, at most `max`.
std::vector<std::string> weak_symbols(const Progress &progress, const std::vector<std::string> &pool,
                                      size_t max = 4);

// The pool for a focus lesson: the weak characters, topped up to at least
// two with the weakest others from `fallback` so there is something to
// tell apart.
std::vector<std::string> focus_pool(std::vector<std::string> weak, const std::vector<std::string> &fallback,
                                    const Progress &progress);

// True once a Koch session has enough answers at the pass mark to move on.
bool koch_lesson_passed(const SessionScore &s, int pass_percent, int min_attempts = 25);

// Compare a copied group with what was sent, character by character.
// Returns one flag per sent symbol.
std::vector<bool> compare_copy(const std::vector<std::string> &sent, const std::string &typed);

}  // namespace morse
