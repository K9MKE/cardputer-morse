// SPDX-License-Identifier: GPL-3.0-or-later
#include "morse_table.h"

#include <cctype>
#include <cstring>

namespace morse {

const std::vector<Code> &table() {
    static const std::vector<Code> t = {
        {"A", ".-", "A", "Alfa"},
        {"B", "-...", "B", "Bravo"},
        {"C", "-.-.", "C", "Charlie"},
        {"D", "-..", "D", "Delta"},
        {"E", ".", "E", "Echo"},
        {"F", "..-.", "F", "Foxtrot"},
        {"G", "--.", "G", "Golf"},
        {"H", "....", "H", "Hotel"},
        {"I", "..", "I", "India"},
        {"J", ".---", "J", "Juliett"},
        {"K", "-.-", "K", "Kilo"},
        {"L", ".-..", "L", "Lima"},
        {"M", "--", "M", "Mike"},
        {"N", "-.", "N", "November"},
        {"O", "---", "O", "Oscar"},
        {"P", ".--.", "P", "Papa"},
        {"Q", "--.-", "Q", "Quebec"},
        {"R", ".-.", "R", "Romeo"},
        {"S", "...", "S", "Sierra"},
        {"T", "-", "T", "Tango"},
        {"U", "..-", "U", "Uniform"},
        {"V", "...-", "V", "Victor"},
        {"W", ".--", "W", "Whiskey"},
        {"X", "-..-", "X", "X-ray"},
        {"Y", "-.--", "Y", "Yankee"},
        {"Z", "--..", "Z", "Zulu"},
        {"0", "-----", "zero", "Zero"},
        {"1", ".----", "one", "One"},
        {"2", "..---", "two", "Two"},
        {"3", "...--", "three", "Three"},
        {"4", "....-", "four", "Four"},
        {"5", ".....", "five", "Five"},
        {"6", "-....", "six", "Six"},
        {"7", "--...", "seven", "Seven"},
        {"8", "---..", "eight", "Eight"},
        {"9", "----.", "nine", "Niner"},
        {".", ".-.-.-", "period", "Period"},
        {",", "--..--", "comma", "Comma"},
        {"?", "..--..", "question mark", "Question mark"},
        {"/", "-..-.", "slash", "Slash"},
        {"=", "-...-", "equals", "Equals"},
        {"+", ".-.-.", "plus", "Plus"},
        {"-", "-....-", "dash", "Dash"},
        {"'", ".----.", "apostrophe", "Apostrophe"},
        {"\"", ".-..-.", "quote", "Quote"},
        {"(", "-.--.", "open parenthesis", "Open parenthesis"},
        {")", "-.--.-", "close parenthesis", "Close parenthesis"},
        {":", "---...", "colon", "Colon"},
        {";", "-.-.-.", "semicolon", "Semicolon"},
        {"@", ".--.-.", "at sign", "At sign"},
        {"!", "-.-.--", "exclamation mark", "Exclamation mark"},
        {"&", ".-...", "ampersand", "Ampersand"},
        {"_", "..--.-", "underscore", "Underscore"},
        {"$", "...-..-", "dollar", "Dollar"},
        // Prosigns. Some share a pattern with a punctuation mark above;
        // pattern lookup returns the punctuation mark in that case.
        {"<AR>", ".-.-.", "A R, end of message", "Alfa Romeo"},
        {"<SK>", "...-.-", "S K, end of contact", "Sierra Kilo"},
        {"<BT>", "-...-", "B T, break", "Bravo Tango"},
        {"<KN>", "-.--.", "K N, go ahead only", "Kilo November"},
        {"<AS>", ".-...", "A S, wait", "Alfa Sierra"},
        {"<HH>", "........", "error", "Error"},
        {"<SOS>", "...---...", "S O S", "Sierra Oscar Sierra"},
    };
    return t;
}

const Code *code_for_symbol(const std::string &symbol) {
    std::string s = symbol;
    for (auto &c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    for (const auto &c : table()) {
        if (s == c.symbol) return &c;
    }
    return nullptr;
}

const char *pattern_for(const std::string &symbol) {
    const Code *c = code_for_symbol(symbol);
    return c ? c->pattern : nullptr;
}

const Code *code_for_pattern(const std::string &pattern) {
    for (const auto &c : table()) {
        if (pattern == c.pattern) return &c;
    }
    return nullptr;
}

std::vector<std::string> tokenize(const std::string &text) {
    std::vector<std::string> out;
    for (size_t i = 0; i < text.size(); ++i) {
        char ch = text[i];
        if (ch == '<') {
            size_t end = text.find('>', i);
            if (end != std::string::npos) {
                std::string tok = text.substr(i, end - i + 1);
                for (auto &c : tok) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                out.push_back(tok);
                i = end;
                continue;
            }
        }
        if (std::isspace(static_cast<unsigned char>(ch))) {
            if (!out.empty() && out.back() != " ") out.push_back(" ");
            continue;
        }
        out.push_back(std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(ch)))));
    }
    while (!out.empty() && out.back() == " ") out.pop_back();
    return out;
}

}  // namespace morse
