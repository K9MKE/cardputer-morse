// SPDX-License-Identifier: GPL-3.0-or-later
// A small JSON reader, enough for Gutendex and POTA replies.
#pragma once

#include <cctype>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace morse {

// Append code point `cp` as UTF-8 (text_source.cpp).
void append_utf8(std::string &out, unsigned long cp);

// A small JSON reader, enough for Gutendex replies.
struct Json {
    enum Type { Null, Bool, Num, Str, Arr, Obj } type = Null;
    double num = 0;
    std::string str;
    std::vector<Json> arr;
    std::vector<std::pair<std::string, Json>> obj;

    const Json &operator[](const std::string &k) const {
        static const Json none;
        for (const auto &[key, v] : obj) {
            if (key == k) return v;
        }
        return none;
    }
};

struct JsonParser {
    const std::string &s;
    size_t i = 0;
    int depth = 0;

    void ws() {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    }
    bool parse(Json &out) {
        ws();
        if (i >= s.size() || ++depth > 64) return false;
        const char c = s[i];
        bool ok = true;
        if (c == '{') {
            out.type = Json::Obj;
            ++i;
            ws();
            if (i < s.size() && s[i] == '}') {
                ++i;
            } else {
                while (ok) {
                    ws();
                    Json key;
                    if (!string(key.str)) return false;
                    ws();
                    if (i >= s.size() || s[i] != ':') return false;
                    ++i;
                    Json v;
                    if (!parse(v)) return false;
                    out.obj.emplace_back(key.str, std::move(v));
                    ws();
                    if (i < s.size() && s[i] == ',') {
                        ++i;
                    } else if (i < s.size() && s[i] == '}') {
                        ++i;
                        break;
                    } else {
                        return false;
                    }
                }
            }
        } else if (c == '[') {
            out.type = Json::Arr;
            ++i;
            ws();
            if (i < s.size() && s[i] == ']') {
                ++i;
            } else {
                while (true) {
                    Json v;
                    if (!parse(v)) return false;
                    out.arr.push_back(std::move(v));
                    ws();
                    if (i < s.size() && s[i] == ',') {
                        ++i;
                    } else if (i < s.size() && s[i] == ']') {
                        ++i;
                        break;
                    } else {
                        return false;
                    }
                }
            }
        } else if (c == '"') {
            out.type = Json::Str;
            ok = string(out.str);
        } else if (s.compare(i, 4, "true") == 0 || s.compare(i, 5, "false") == 0) {
            out.type = Json::Bool;
            out.num = s[i] == 't';
            i += s[i] == 't' ? 4 : 5;
        } else if (s.compare(i, 4, "null") == 0) {
            i += 4;
        } else {
            out.type = Json::Num;
            char *end = nullptr;
            out.num = std::strtod(s.c_str() + i, &end);
            if (end == s.c_str() + i) return false;
            i = static_cast<size_t>(end - s.c_str());
        }
        --depth;
        return ok;
    }
    bool string(std::string &out) {
        if (i >= s.size() || s[i] != '"') return false;
        ++i;
        while (i < s.size() && s[i] != '"') {
            if (s[i] == '\\' && i + 1 < s.size()) {
                const char e = s[++i];
                switch (e) {
                    case 'n': out += '\n'; break;
                    case 't': out += '\t'; break;
                    case 'u': {
                        if (i + 4 >= s.size()) return false;
                        append_utf8(out, std::strtoul(s.substr(i + 1, 4).c_str(), nullptr, 16));
                        i += 4;
                        break;
                    }
                    default: out += e; break;
                }
                ++i;
            } else {
                out += s[i++];
            }
        }
        if (i >= s.size()) return false;
        ++i;
        return true;
    }
};


// Parse `text`; false if it is not valid JSON.
inline bool parse_json(const std::string &text, Json &out) {
    JsonParser p{text};
    return p.parse(out);
}

}  // namespace morse
