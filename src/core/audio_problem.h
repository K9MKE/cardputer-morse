// SPDX-License-Identifier: GPL-3.0-or-later
// Plain-language reasons for having no sound.
#pragma once

#include <string>

namespace morse {

// What to tell the user when the speaker would not open. `err` is the
// negative errno from ALSA, `reason` its text. `pipewire` is true if a
// PipeWire server is running: a busy card then usually means that ALSA
// programs bypass it, which the pipewire-alsa package fixes.
std::string audio_problem_text(int err, const std::string &reason, bool pipewire);

}  // namespace morse
