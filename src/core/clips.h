// SPDX-License-Identifier: GPL-3.0-or-later
// Voice clips: loading WAV files and finding the clip for a character or
// word. Clips are made by tools/gen_voice.py.
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace morse {

using Pcm = std::vector<int16_t>;
using PcmPtr = std::shared_ptr<const Pcm>;

// File-name id for a symbol: "K", "7", "pro_AR", or "u2f" for "/".
std::string clip_id(const std::string &symbol);

// Read a 16-bit PCM WAV (mono or stereo) and resample it to `rate`.
// Returns nullptr on error.
PcmPtr load_wav(const std::string &path, int rate);

class ClipLibrary {
public:
    // `dir` holds char_*.wav, phon_*.wav and word_*.wav.
    void set_dir(const std::string &dir, int rate);
    const std::string &dir() const { return dir_; }

    // Clip by file name without ".wav" ("phon_K"). Cached; nullptr if the
    // file does not exist.
    PcmPtr get(const std::string &name);

    // How many clips the directory holds (0 means no voice installed).
    int count() const { return count_; }

private:
    std::mutex mu_;
    std::string dir_;
    int rate_ = 48000;
    int count_ = 0;
    std::map<std::string, PcmPtr> cache_;
};

// Find the app's data directory: $CM_DATA_DIR, the installed location
// /usr/share/APPLaunch/apps/cardputer-morse, or ./data when running from
// a source checkout.
std::string find_data_dir();

// Read a word list (one word per line, "#" comments, "WORD|spoken").
// Returns the words, upper-cased.
std::vector<std::string> load_word_list(const std::string &path);

}  // namespace morse
