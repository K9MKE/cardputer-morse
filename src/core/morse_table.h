// SPDX-License-Identifier: GPL-3.0-or-later
// Morse code alphabet: characters, digits, punctuation and prosigns.
#pragma once

#include <string>
#include <vector>

namespace morse {

// One entry in the code table. `symbol` is the text shown to the user
// ("A", "?", "<AR>"); `pattern` is dots and dashes (".-").
struct Code {
    const char *symbol;
    const char *pattern;
    const char *spoken;    // letter name for speech ("A", "question mark")
    const char *phonetic;  // phonetic word ("Alfa"), or the spoken name
};

// The full table, in a stable order.
const std::vector<Code> &table();

// Pattern for a symbol, or nullptr if unknown. Lookup is case-insensitive
// for letters. Prosigns are written in angle brackets: "<AR>".
const char *pattern_for(const std::string &symbol);

// Symbol for a pattern, or nullptr if no character has that pattern.
const Code *code_for_pattern(const std::string &pattern);

// Code entry for a symbol, or nullptr.
const Code *code_for_symbol(const std::string &symbol);

// Split text into symbols: single characters, spaces as " ", and
// "<XX>" prosigns kept whole. Letters are upper-cased.
std::vector<std::string> tokenize(const std::string &text);

}  // namespace morse
