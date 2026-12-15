// SPDX-License-Identifier: GPL-3.0-or-later
#include "clips.h"

#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

namespace morse {

std::string clip_id(const std::string &symbol) {
    if (symbol.size() == 1 && std::isalnum(static_cast<unsigned char>(symbol[0]))) {
        return std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(symbol[0]))));
    }
    if (symbol.size() > 2 && symbol.front() == '<' && symbol.back() == '>') {
        return "pro_" + symbol.substr(1, symbol.size() - 2);
    }
    if (symbol.size() == 1) {
        char b[8];
        std::snprintf(b, sizeof(b), "u%02x", static_cast<unsigned char>(symbol[0]));
        return b;
    }
    return symbol;
}

namespace {
uint32_t rd32(const unsigned char *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (uint32_t(p[3]) << 24); }
uint16_t rd16(const unsigned char *p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
}  // namespace

PcmPtr load_wav(const std::string &path, int rate) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return nullptr;
    std::vector<unsigned char> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (d.size() < 44 || std::memcmp(d.data(), "RIFF", 4) || std::memcmp(d.data() + 8, "WAVE", 4)) return nullptr;
    int channels = 0, src_rate = 0, bits = 0;
    const unsigned char *data = nullptr;
    size_t data_len = 0;
    for (size_t pos = 12; pos + 8 <= d.size();) {
        const uint32_t len = rd32(&d[pos + 4]);
        const unsigned char *body = &d[pos + 8];
        if (pos + 8 + len > d.size()) break;
        if (!std::memcmp(&d[pos], "fmt ", 4) && len >= 16) {
            if (rd16(body) != 1) return nullptr;  // PCM only
            channels = rd16(body + 2);
            src_rate = static_cast<int>(rd32(body + 4));
            bits = rd16(body + 14);
        } else if (!std::memcmp(&d[pos], "data", 4)) {
            data = body;
            data_len = len;
        }
        pos += 8 + len + (len & 1);
    }
    if (!data || bits != 16 || channels < 1 || src_rate <= 0) return nullptr;
    const size_t frames = data_len / (2 * channels);
    std::vector<int16_t> mono(frames);
    for (size_t i = 0; i < frames; ++i) {
        mono[i] = static_cast<int16_t>(rd16(data + i * 2 * channels));
    }
    // Linear resample to the engine rate.
    auto out = std::make_shared<Pcm>();
    if (src_rate == rate) {
        *out = std::move(mono);
        return out;
    }
    const double step = static_cast<double>(src_rate) / rate;
    const size_t n = static_cast<size_t>(frames / step);
    out->resize(n);
    for (size_t i = 0; i < n; ++i) {
        const double x = i * step;
        const size_t k = static_cast<size_t>(x);
        const double t = x - k;
        const int a = mono[k];
        const int b = k + 1 < frames ? mono[k + 1] : a;
        (*out)[i] = static_cast<int16_t>(a + (b - a) * t);
    }
    return out;
}

void ClipLibrary::set_dir(const std::string &dir, int rate) {
    std::lock_guard<std::mutex> lk(mu_);
    dir_ = dir;
    rate_ = rate;
    cache_.clear();
    count_ = 0;
    if (DIR *d = opendir(dir.c_str())) {
        while (dirent *e = readdir(d)) {
            const size_t n = std::strlen(e->d_name);
            if (n > 4 && std::strcmp(e->d_name + n - 4, ".wav") == 0) ++count_;
        }
        closedir(d);
    }
}

PcmPtr ClipLibrary::get(const std::string &name) {
    std::lock_guard<std::mutex> lk(mu_);
    auto it = cache_.find(name);
    if (it != cache_.end()) return it->second;
    PcmPtr p = dir_.empty() ? nullptr : load_wav(dir_ + "/" + name + ".wav", rate_);
    cache_[name] = p;
    return p;
}

std::string find_data_dir() {
    auto is_dir = [](const std::string &p) {
        struct stat st;
        return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
    };
    const char *env = std::getenv("CM_DATA_DIR");
    if (env && *env && is_dir(env)) return env;
    const std::string installed = "/usr/share/APPLaunch/apps/cardputer-morse";
    if (is_dir(installed + "/words")) return installed;
    if (is_dir("data/words")) return "data";
    return installed;
}

std::vector<std::string> load_word_list(const std::string &path) {
    std::vector<std::string> out;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        const size_t bar = line.find('|');
        if (bar != std::string::npos) line = line.substr(0, bar);
        std::string w;
        for (char c : line) {
            if (!std::isspace(static_cast<unsigned char>(c))) w += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        if (w.empty() || w[0] == '#') continue;
        out.push_back(w);
    }
    return out;
}

}  // namespace morse
