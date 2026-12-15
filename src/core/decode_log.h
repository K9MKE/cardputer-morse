// SPDX-License-Identifier: GPL-3.0-or-later
// Saves decoded text to files, one per session, with times.
#pragma once

#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

namespace morse {

class DecodeLog {
public:
    ~DecodeLog() { stop(); }

    // Where logs go: $CM_DECODE_DIR, else ~/morse-decodes.
    static std::string default_dir();
    // Saved logs, newest first (full paths).
    static std::vector<std::string> list(const std::string &dir);

    // Open a new file named decode-YYYYMMDD-HHMMSS.txt in `dir`.
    bool start(const std::string &dir, const std::string &header);
    void stop();
    bool active() const { return f_ != nullptr; }
    const std::string &path() const { return path_; }

    // Append decoded text. After a pause of `pause_s` or more, a new line
    // starts with the time and `tag` (such as "650 Hz 20 WPM").
    void append(const std::string &text, const std::string &tag, std::time_t now, int pause_s = 10);

private:
    std::FILE *f_ = nullptr;
    std::string path_;
    std::time_t last_ = 0;
};

}  // namespace morse
