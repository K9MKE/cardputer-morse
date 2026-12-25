// SPDX-License-Identifier: GPL-3.0-or-later
#include "core/audio_problem.h"

#include <cerrno>

namespace morse {

std::string audio_problem_text(int err, const std::string &reason, bool pipewire) {
    if (err != -EBUSY) return "The speaker would not open: " + reason + ".";
    std::string s = "Another program is using the speaker.";
    if (pipewire) s += " To share it: sudo apt install pipewire-alsa, then restart Morse.";
    return s;
}

}  // namespace morse
