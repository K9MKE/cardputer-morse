// SPDX-License-Identifier: GPL-3.0-or-later
#include "text_source.h"

#include <sys/stat.h>
#include <sys/wait.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <regex>
#include <sstream>

#include "morse_table.h"

namespace morse {

// ================================================================ fetching
namespace {

bool safe_url(const std::string &url) {
    if (url.rfind("http://", 0) != 0 && url.rfind("https://", 0) != 0) return false;
    for (unsigned char c : url) {
        if (c <= ' ' || c == '\'' || c == '"' || c == '\\' || c == '`' || c >= 127) return false;
    }
    return true;
}

int run(const std::string &cmd, std::string &out) {
    out.clear();
    FILE *p = popen(cmd.c_str(), "r");
    if (!p) return -1;
    char buf[8192];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), p)) > 0) {
        out.append(buf, n);
        if (out.size() > 16u * 1024 * 1024) break;  // 16 MB is plenty
    }
    const int st = pclose(p);
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

}  // namespace

bool fetch_url(const std::string &url, std::string &body, std::string &err, int timeout_s) {
    if (!safe_url(url)) {
        err = "not a web address";
        return false;
    }
    const std::string ua = "CardputerMorse/1.0 (+https://github.com/K9MKE/cardputer-morse)";
    const std::string t = std::to_string(timeout_s);
    int rc = run("curl -fsSL --max-time " + t + " -A '" + ua + "' '" + url + "' 2>/dev/null", body);
    if (rc == 127) rc = run("wget -q -T " + t + " -U '" + ua + "' -O - '" + url + "' 2>/dev/null", body);
    if (rc != 0) {
        switch (rc) {
            case 127: err = "curl is not installed"; break;
            case 6: case 7: err = "no network connection"; break;
            case 22: err = "the site refused the request"; break;
            case 28: err = "the site took too long"; break;
            default: err = "download failed (curl " + std::to_string(rc) + ")"; break;
        }
        return false;
    }
    if (body.empty()) {
        err = "empty reply";
        return false;
    }
    return true;
}

AsyncFetch::~AsyncFetch() = default;

void AsyncFetch::start(const std::string &url, int timeout_s) {
    auto st = std::make_shared<State>();
    state_ = st;
    ok_ = false;
    body_.clear();
    err_.clear();
    std::thread([st, url, timeout_s] {
        st->ok = fetch_url(url, st->body, st->err, timeout_s);
        st->done = true;
    }).detach();
}

bool AsyncFetch::finished() {
    if (!state_ || !state_->done) return false;
    ok_ = state_->ok;
    body_ = std::move(state_->body);
    err_ = std::move(state_->err);
    state_.reset();
    return true;
}

// ================================================================ cache
std::string WebCache::default_dir() {
    if (const char *d = std::getenv("CM_CACHE_DIR"); d && *d) return d;
    const char *home = std::getenv("HOME");
    return std::string(home && *home ? home : ".") + "/.cache/cardputer-morse/web";
}

std::string WebCache::path(const std::string &url) const {
    uint64_t h = 1469598103934665603ull;  // FNV-1a
    for (unsigned char c : url) {
        h ^= c;
        h *= 1099511628211ull;
    }
    char name[32];
    std::snprintf(name, sizeof(name), "%016llx.txt", static_cast<unsigned long long>(h));
    return dir_ + "/" + name;
}

void WebCache::put(const std::string &url, const std::string &body) const {
    // mkdir -p for the two or three levels under $HOME.
    for (size_t p = dir_.find('/', 1); ; p = dir_.find('/', p + 1)) {
        mkdir(dir_.substr(0, p).c_str(), 0755);
        if (p == std::string::npos) break;
    }
    std::ofstream f(path(url), std::ios::binary);
    f << body;
}

bool WebCache::get(const std::string &url, std::string &body, long *saved_at) const {
    const std::string p = path(url);
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    body = ss.str();
    if (saved_at) {
        struct stat st;
        *saved_at = stat(p.c_str(), &st) == 0 ? static_cast<long>(st.st_mtime) : 0;
    }
    return !body.empty();
}

// ================================================================ text
namespace {

void append_utf8(std::string &out, unsigned long cp) {
    // Typographic characters to plain ASCII first.
    switch (cp) {
        case 0x2018: case 0x2019: case 0x201A: case 0x2032: out += '\''; return;
        case 0x201C: case 0x201D: case 0x201E: case 0x2033: out += '"'; return;
        case 0x2010: case 0x2011: case 0x2012: case 0x2013: case 0x2014: case 0x2015: case 0x2212: out += '-'; return;
        case 0x2026: out += "..."; return;
        case 0xA0: out += ' '; return;
        default: break;
    }
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

std::string decode_entities(const std::string &s) {
    static const std::pair<const char *, unsigned long> named[] = {
        {"amp", '&'},      {"lt", '<'},       {"gt", '>'},      {"quot", '"'},     {"apos", '\''},
        {"nbsp", 0xA0},    {"rsquo", 0x2019}, {"lsquo", 0x2018}, {"rdquo", 0x201D}, {"ldquo", 0x201C},
        {"mdash", 0x2014}, {"ndash", 0x2013}, {"hellip", 0x2026}, {"deg", 0xB0},    {"copy", 0xA9},
    };
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '&') {
            out += s[i];
            continue;
        }
        const size_t semi = s.find(';', i);
        if (semi == std::string::npos || semi - i > 10) {
            out += '&';
            continue;
        }
        const std::string e = s.substr(i + 1, semi - i - 1);
        bool done = false;
        if (!e.empty() && e[0] == '#') {
            const bool hex = e.size() > 1 && (e[1] == 'x' || e[1] == 'X');
            const unsigned long cp = std::strtoul(e.c_str() + (hex ? 2 : 1), nullptr, hex ? 16 : 10);
            if (cp) {
                append_utf8(out, cp);
                done = true;
            }
        } else {
            for (const auto &[name, cp] : named) {
                if (e == name) {
                    append_utf8(out, cp);
                    done = true;
                    break;
                }
            }
        }
        if (done) {
            i = semi;
        } else {
            out += '&';
        }
    }
    return out;
}

std::string remove_tags(const std::string &s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '<') {
            out += s[i];
            continue;
        }
        const size_t end = s.find('>', i);
        if (end == std::string::npos) break;
        std::string tag = s.substr(i + 1, std::min<size_t>(end - i - 1, 12));
        for (auto &c : tag) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        // Drop scripts and styles with their content.
        if (tag.rfind("script", 0) == 0 || tag.rfind("style", 0) == 0) {
            const std::string name = tag.rfind("script", 0) == 0 ? "</script" : "</style";
            const size_t close = s.find(name, end);
            const size_t close_end = close == std::string::npos ? std::string::npos : s.find('>', close);
            if (close_end == std::string::npos) break;
            i = close_end;
            out += ' ';
            continue;
        }
        const bool block = tag.rfind("br", 0) == 0 || tag.rfind("p", 0) == 0 || tag.rfind("/p", 0) == 0 ||
                           tag.rfind("div", 0) == 0 || tag.rfind("/div", 0) == 0 || tag.rfind("li", 0) == 0 ||
                           tag.rfind("tr", 0) == 0 || tag.rfind("/h", 0) == 0;
        out += block ? '\n' : ' ';
        i = end;
    }
    return out;
}

}  // namespace

std::string strip_html(const std::string &s) {
    // Feeds often escape their HTML (&lt;p&gt;), so decode, strip, decode.
    return decode_entities(remove_tags(decode_entities(s)));
}

std::string to_morse_text(const std::string &in) {
    std::string out;
    out.reserve(in.size());
    auto put = [&](char c) {
        if (c == ' ') {
            if (!out.empty() && out.back() != ' ') out += ' ';
            return;
        }
        // No space before closing punctuation ("ROSE ." from markup).
        if ((c == '.' || c == ',' || c == '?' || c == '!' || c == ';' || c == ':') && !out.empty() && out.back() == ' ') {
            out.pop_back();
        }
        out += c;
    };
    for (size_t i = 0; i < in.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(in[i]);
        if (c >= 0x80) {
            // UTF-8: map the typographic characters, drop the rest.
            unsigned long cp = 0;
            int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
            cp = c & (0x3F >> extra);
            for (int k = 0; k < extra && i + 1 < in.size(); ++k) cp = (cp << 6) | (static_cast<unsigned char>(in[++i]) & 0x3F);
            std::string mapped;
            append_utf8(mapped, cp);
            if (mapped.size() >= 1 && static_cast<unsigned char>(mapped[0]) < 0x80) {
                for (char m : mapped) put(m);
            } else if (cp >= 0xC0 && cp <= 0xFF) {
                // Accented Latin letters: keep the base letter.
                static const char *base = "AAAAAAACEEEEIIIIDNOOOOO*OUUUUYTSaaaaaaaceeeeiiiidnooooo/ouuuuyty";
                const char b = base[cp - 0xC0];
                if (std::isalpha(static_cast<unsigned char>(b))) put(static_cast<char>(std::toupper(b)));
            }
            continue;
        }
        if (std::isspace(c)) {
            put(' ');
        } else if (std::isalnum(c)) {
            put(static_cast<char>(std::toupper(c)));
        } else {
            const std::string sym(1, static_cast<char>(c));
            if (code_for_symbol(sym)) {
                put(static_cast<char>(c));
            } else if (c == '[' || c == '{') {
                put('(');
            } else if (c == ']' || c == '}') {
                put(')');
            } else if (c == '*' || c == '#' || c == '|' || c == '~' || c == '^' || c == '<' || c == '>' || c == '%') {
                put(' ');
            }
        }
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// ================================================================ feeds
namespace {

// Content of the first <tag ...>...</tag> in [from, to), or "".
std::string tag_text(const std::string &s, size_t from, size_t to, const std::string &tag, size_t *after = nullptr) {
    size_t p = from;
    while (true) {
        p = s.find("<" + tag, p);
        if (p == std::string::npos || p >= to) return "";
        const char next = s[p + 1 + tag.size()];
        if (next == '>' || next == ' ' || next == '/' || next == '\t' || next == '\n') break;
        p += 1;
    }
    const size_t open_end = s.find('>', p);
    if (open_end == std::string::npos || open_end >= to) return "";
    if (s[open_end - 1] == '/') {
        if (after) *after = open_end + 1;
        return s.substr(p, open_end - p + 1);  // self-closing: return the tag itself
    }
    const size_t close = s.find("</" + tag, open_end);
    if (close == std::string::npos || close > to) return "";
    if (after) *after = close;
    std::string body = s.substr(open_end + 1, close - open_end - 1);
    const size_t cd = body.find("<![CDATA[");
    if (cd != std::string::npos) {
        const size_t ce = body.find("]]>", cd);
        body = body.substr(cd + 9, (ce == std::string::npos ? body.size() : ce) - cd - 9);
    }
    return body;
}

std::string attr(const std::string &tag, const std::string &name) {
    const size_t p = tag.find(name + "=\"");
    if (p == std::string::npos) return "";
    const size_t e = tag.find('"', p + name.size() + 2);
    return tag.substr(p + name.size() + 2, e - p - name.size() - 2);
}

std::string trim(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.pop_back();
    size_t i = 0;
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    return s.substr(i);
}

}  // namespace

std::vector<FeedItem> parse_feed(const std::string &xml) {
    std::vector<FeedItem> items;
    const bool atom = xml.find("<entry") != std::string::npos && xml.find("<item") == std::string::npos;
    const std::string el = atom ? "entry" : "item";
    size_t p = 0;
    while (items.size() < 50) {
        p = xml.find("<" + el, p);
        if (p == std::string::npos) break;
        const char next = xml[p + 1 + el.size()];
        if (next != '>' && next != ' ') {
            ++p;
            continue;
        }
        size_t end = xml.find("</" + el, p);
        if (end == std::string::npos) end = xml.size();
        FeedItem it;
        it.title = trim(strip_html(tag_text(xml, p, end, "title")));
        std::string body;
        for (const char *t : {"content:encoded", "description", "summary", "content"}) {
            body = tag_text(xml, p, end, t);
            if (!body.empty()) break;
        }
        it.text = trim(strip_html(body));
        std::string link = tag_text(xml, p, end, "link");
        if (link.rfind("<link", 0) == 0) link = attr(link, "href");
        it.link = trim(link);
        if (!it.title.empty() || !it.text.empty()) items.push_back(it);
        p = end + 1;
    }
    return items;
}

std::vector<NewsSource> load_news_sources(const std::vector<std::string> &files) {
    std::vector<NewsSource> out;
    for (const auto &f : files) {
        std::ifstream in(f);
        std::string line;
        while (std::getline(in, line)) {
            line = trim(line);
            if (line.empty() || line[0] == '#') continue;
            std::vector<std::string> parts;
            std::stringstream ss(line);
            std::string part;
            while (std::getline(ss, part, '|')) parts.push_back(trim(part));
            if (parts.size() == 2) {
                out.push_back({parts[0], parts[1], false});
            } else if (parts.size() == 3 && parts[1] == "w1aw") {
                out.push_back({parts[0], parts[2], true});
            }
        }
    }
    return out;
}

std::vector<std::pair<std::string, std::string>> w1aw_links(const std::string &html) {
    std::vector<std::pair<std::string, std::string>> out;
    // General, propagation and DX archives use w1awbulletinsissue,
    // w1awbulletinspropagationissue and so on.
    static const std::regex re(R"((w1awbulletins[a-z]*issue)\?issue=(\d{4}-\d{2}-\d{2})&(?:amp;)?code=(ARL[A-Z]?\d+))");
    for (auto it = std::sregex_iterator(html.begin(), html.end(), re); it != std::sregex_iterator(); ++it) {
        const std::string page = (*it)[1], date = (*it)[2], code = (*it)[3];
        const std::string url = "https://www.arrl.org/" + page + "?issue=" + date + "&code=" + code;
        const std::string name = code + " " + date;
        if (std::none_of(out.begin(), out.end(), [&](const auto &x) { return x.second == url; })) out.emplace_back(name, url);
        if (out.size() >= 20) break;
    }
    return out;
}

std::string w1aw_text(const std::string &html) {
    const std::string t = strip_html(html);
    std::string lower = t;
    for (auto &c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    size_t start = lower.find("qst de w1aw");
    if (start == std::string::npos) start = lower.find("zczc");
    if (start == std::string::npos) return "";
    size_t end = t.find("NNNN", start);
    if (end == std::string::npos) end = std::min(t.size(), start + 6000);
    return trim(t.substr(start, end - start));
}

// ================================================================ books
namespace {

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

}  // namespace

std::vector<BookInfo> load_book_list(const std::string &file) {
    std::vector<BookInfo> out;
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        std::vector<std::string> parts;
        std::stringstream ss(line);
        std::string part;
        while (std::getline(ss, part, '|')) parts.push_back(trim(part));
        if (parts.size() >= 2) out.push_back({std::atoi(parts[0].c_str()), parts[1], parts.size() > 2 ? parts[2] : ""});
    }
    return out;
}

std::vector<BookInfo> parse_gutendex(const std::string &json) {
    std::vector<BookInfo> out;
    Json root;
    JsonParser p{json};
    if (!p.parse(root)) return out;
    for (const auto &r : root["results"].arr) {
        BookInfo b;
        b.id = static_cast<int>(r["id"].num);
        b.title = r["title"].str;
        if (!r["authors"].arr.empty()) {
            // Gutendex gives "Last, First"; show "First Last".
            std::string n = r["authors"].arr[0]["name"].str;
            const size_t comma = n.find(", ");
            if (comma != std::string::npos) n = n.substr(comma + 2) + " " + n.substr(0, comma);
            b.author = n;
        }
        if (b.id > 0 && r["copyright"].type == Json::Bool && r["copyright"].num) continue;  // not public domain
        if (b.id > 0) out.push_back(b);
    }
    return out;
}

std::string gutendex_search_url(const std::string &query) {
    std::string q;
    for (unsigned char c : query) {
        if (std::isalnum(c)) {
            q += static_cast<char>(c);
        } else if (c == ' ') {
            q += "%20";
        }
    }
    return "https://gutendex.com/books/?languages=en&search=" + q;
}

std::string gutenberg_text_url(int id) {
    return "https://www.gutenberg.org/cache/epub/" + std::to_string(id) + "/pg" + std::to_string(id) + ".txt";
}

std::string gutenberg_body(const std::string &text) {
    size_t start = text.find("*** START OF");
    if (start != std::string::npos) {
        start = text.find('\n', start);
        if (start == std::string::npos) start = 0;
    } else {
        start = 0;
    }
    size_t end = text.find("*** END OF", start);
    if (end == std::string::npos) end = text.size();
    return trim(text.substr(start, end - start));
}

size_t story_start(const std::string &body) {
    // Heading lines: CHAPTER I, Chapter 1, BOOK ONE, PART I, STAVE I, ...
    static const std::regex heading(
        R"((^|\n)[ \t]*(CHAPTER|Chapter|BOOK|Book|PART|Part|STAVE|Stave|LETTER|Letter|ADVENTURE|Adventure)[ \t.]+([IVXLC]+|[0-9]+|ONE|One|THE FIRST|The First)\b[^\n]*)");
    std::vector<size_t> at;
    for (auto it = std::sregex_iterator(body.begin(), body.end(), heading); it != std::sregex_iterator() && at.size() < 400;
         ++it) {
        at.push_back(static_cast<size_t>(it->position(0)) + ((*it)[1].length() ? 1 : 0));
    }
    // A contents list has headings close together; the story's first
    // chapter is followed by a long stretch of text.
    for (size_t i = 0; i < at.size(); ++i) {
        const size_t next = i + 1 < at.size() ? at[i + 1] : body.size();
        if (next - at[i] > 1500) return at[i] > body.size() / 3 ? 0 : at[i];
    }
    return 0;
}

// ================================================================ bookshelf
Bookshelf::Bookshelf(std::string dir) : dir_(std::move(dir)) { load_index(); }

std::string Bookshelf::default_dir() {
    if (const char *d = std::getenv("CM_BOOK_DIR"); d && *d) return d;
    const char *home = std::getenv("HOME");
    return std::string(home && *home ? home : ".") + "/morse-books";
}

std::string Bookshelf::path_for(int id) const { return dir_ + "/pg" + std::to_string(id) + ".txt"; }

bool Bookshelf::has(int id) const {
    struct stat st;
    return stat(path_for(id).c_str(), &st) == 0 && st.st_size > 0;
}

std::string Bookshelf::load(int id) const {
    std::ifstream f(path_for(id));
    std::stringstream ss;
    ss << f.rdbuf();
    return to_morse_text(ss.str());
}

bool Bookshelf::store(int id, const std::string &raw, const BookInfo &info) {
    mkdir(dir_.c_str(), 0755);
    std::ofstream f(path_for(id));
    if (!f) return false;
    // Title and author first, then straight into chapter one.
    const std::string body = gutenberg_body(raw);
    f << info.title << ".\n";
    if (!info.author.empty()) f << "By " << info.author << ".\n";
    f << "\n" << body.substr(story_start(body));
    if (!f) return false;
    index_.erase(std::remove_if(index_.begin(), index_.end(), [&](const Entry &e) { return e.info.id == id; }),
                 index_.end());
    index_.insert(index_.begin(), Entry{info, 0});
    save_index();
    return true;
}

std::vector<BookInfo> Bookshelf::books() const {
    std::vector<BookInfo> out;
    for (const auto &e : index_) {
        if (has(e.info.id)) out.push_back(e.info);
    }
    return out;
}

size_t Bookshelf::position(int id) const {
    for (const auto &e : index_) {
        if (e.info.id == id) return e.pos;
    }
    return 0;
}

void Bookshelf::set_position(int id, size_t pos) {
    for (size_t i = 0; i < index_.size(); ++i) {
        if (index_[i].info.id == id) {
            Entry e = index_[i];
            e.pos = pos;
            index_.erase(index_.begin() + static_cast<long>(i));
            index_.insert(index_.begin(), e);
            save_index();
            return;
        }
    }
}

void Bookshelf::load_index() {
    index_.clear();
    std::ifstream in(dir_ + "/index.txt");
    std::string line;
    while (std::getline(in, line)) {
        std::vector<std::string> parts;
        std::stringstream ss(line);
        std::string part;
        while (std::getline(ss, part, '|')) parts.push_back(part);
        if (parts.size() < 3) continue;
        Entry e;
        e.info.id = std::atoi(parts[0].c_str());
        e.pos = static_cast<size_t>(std::strtoull(parts[1].c_str(), nullptr, 10));
        e.info.title = parts[2];
        e.info.author = parts.size() > 3 ? parts[3] : "";
        if (e.info.id > 0) index_.push_back(e);
    }
}

void Bookshelf::save_index() const {
    mkdir(dir_.c_str(), 0755);
    std::ofstream out(dir_ + "/index.txt");
    auto clean = [](std::string t) {
        std::replace(t.begin(), t.end(), '|', '/');
        std::replace(t.begin(), t.end(), '\n', ' ');
        return t;
    };
    for (const auto &e : index_) {
        out << e.info.id << '|' << e.pos << '|' << clean(e.info.title) << '|' << clean(e.info.author) << '\n';
    }
}

}  // namespace morse
