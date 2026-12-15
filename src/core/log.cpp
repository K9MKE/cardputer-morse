// SPDX-License-Identifier: GPL-3.0-or-later
#include "log.h"

#include <sys/stat.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <mutex>

namespace morse::log {

namespace {
std::mutex g_mu;
FILE *g_file = nullptr;
std::string g_path;
std::deque<std::string> g_recent;
std::atomic<bool> g_debug{false};
constexpr size_t kKeep = 200;
constexpr long kMaxBytes = 256 * 1024;

void mkdirs(const std::string &path) {
    for (size_t p = path.find('/', 1); p != std::string::npos; p = path.find('/', p + 1)) {
        mkdir(path.substr(0, p).c_str(), 0755);
    }
}

void vwrite(const char *fmt, va_list ap) {
    char msg[512];
    std::vsnprintf(msg, sizeof(msg), fmt, ap);
    timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    tm t;
    localtime_r(&ts.tv_sec, &t);
    char line[600];
    std::snprintf(line, sizeof(line), "%02d:%02d:%02d.%03ld %s", t.tm_hour, t.tm_min, t.tm_sec,
                  ts.tv_nsec / 1000000, msg);
    std::lock_guard<std::mutex> lk(g_mu);
    std::fprintf(stderr, "%s\n", line);
    if (g_file) {
        std::fprintf(g_file, "%s\n", line);
        std::fflush(g_file);
    }
    g_recent.emplace_back(line);
    while (g_recent.size() > kKeep) g_recent.pop_front();
}
}  // namespace

std::string default_path() {
    const char *xdg = std::getenv("XDG_STATE_HOME");
    std::string base;
    if (xdg && *xdg) {
        base = xdg;
    } else {
        const char *home = std::getenv("HOME");
        base = std::string(home && *home ? home : "/tmp") + "/.local/state";
    }
    return base + "/cardputer-morse/cardputer-morse.log";
}

void init(const std::string &path) {
    std::lock_guard<std::mutex> lk(g_mu);
    if (g_file) std::fclose(g_file);
    mkdirs(path);
    struct stat st;
    const bool too_big = stat(path.c_str(), &st) == 0 && st.st_size > kMaxBytes;
    g_file = std::fopen(path.c_str(), too_big ? "w" : "a");
    g_path = g_file ? path : "";
}

const std::string &path() { return g_path; }

void info(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vwrite(fmt, ap);
    va_end(ap);
}

void set_debug(bool on) { g_debug.store(on); }
bool debug() { return g_debug.load(); }

void debug_line(const char *fmt, ...) {
    if (!g_debug.load()) return;
    va_list ap;
    va_start(ap, fmt);
    vwrite(fmt, ap);
    va_end(ap);
}

std::vector<std::string> recent(size_t n) {
    std::lock_guard<std::mutex> lk(g_mu);
    const size_t start = g_recent.size() > n ? g_recent.size() - n : 0;
    return {g_recent.begin() + static_cast<long>(start), g_recent.end()};
}

}  // namespace morse::log
