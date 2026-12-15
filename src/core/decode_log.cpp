// SPDX-License-Identifier: GPL-3.0-or-later
#include "decode_log.h"

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cstdlib>

namespace morse {

std::string DecodeLog::default_dir() {
    if (const char *d = std::getenv("CM_DECODE_DIR"); d && *d) return d;
    const char *home = std::getenv("HOME");
    return std::string(home && *home ? home : ".") + "/morse-decodes";
}

std::vector<std::string> DecodeLog::list(const std::string &dir) {
    std::vector<std::string> out;
    if (DIR *d = opendir(dir.c_str())) {
        while (dirent *e = readdir(d)) {
            const std::string n = e->d_name;
            if (n.rfind("decode-", 0) == 0 && n.size() > 4 && n.substr(n.size() - 4) == ".txt") out.push_back(dir + "/" + n);
        }
        closedir(d);
    }
    // Names sort by time; newest first.
    std::sort(out.rbegin(), out.rend());
    return out;
}

bool DecodeLog::start(const std::string &dir, const std::string &header) {
    stop();
    mkdir(dir.c_str(), 0755);
    const std::time_t now = std::time(nullptr);
    char name[64];
    std::strftime(name, sizeof(name), "decode-%Y%m%d-%H%M%S.txt", std::localtime(&now));
    path_ = dir + "/" + name;
    f_ = std::fopen(path_.c_str(), "a");
    if (!f_) return false;
    char when[64];
    std::strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
    std::fprintf(f_, "# Cardputer Morse decode log, started %s\n# %s\n", when, header.c_str());
    std::fflush(f_);
    last_ = 0;
    return true;
}

void DecodeLog::stop() {
    if (f_) {
        std::fputc('\n', f_);
        std::fclose(f_);
    }
    f_ = nullptr;
}

void DecodeLog::append(const std::string &text, const std::string &tag, std::time_t now, int pause_s) {
    if (!f_ || text.empty()) return;
    if (!last_ || now - last_ >= pause_s) {
        char when[16];
        std::strftime(when, sizeof(when), "%H:%M:%S", std::localtime(&now));
        std::fprintf(f_, "\n[%s %s] ", when, tag.c_str());
    }
    last_ = now;
    std::fputs(text.c_str(), f_);
    std::fflush(f_);
}

}  // namespace morse
