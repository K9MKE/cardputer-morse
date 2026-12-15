// SPDX-License-Identifier: GPL-3.0-or-later
// Simple logging to stderr and a log file, with a copy of the most recent
// lines kept in memory for the About screen.
//
// Log file: $XDG_STATE_HOME/cardputer-morse/cardputer-morse.log, or
// ~/.local/state/cardputer-morse/cardputer-morse.log. It is started fresh
// when it grows past 256 KB.
#pragma once

#include <string>
#include <vector>

namespace morse::log {

std::string default_path();
// Open the log file. Safe to skip (then only stderr is used).
void init(const std::string &path = default_path());
const std::string &path();

// printf-style. Thread-safe.
void info(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

// Verbose logging (key codes, paddle edges) only when enabled.
void set_debug(bool on);
bool debug();
void debug_line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

// The last `n` lines logged.
std::vector<std::string> recent(size_t n);

}  // namespace morse::log
