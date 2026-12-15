// SPDX-License-Identifier: GPL-3.0-or-later
#include "custom_lists.h"

#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>

#include "morse_table.h"

namespace morse {

std::string custom_lists_dir() {
    if (const char *d = std::getenv("CM_LISTS_DIR"); d && *d) return d;
    const char *home = std::getenv("HOME");
    return std::string(home ? home : ".") + "/morse-lists";
}

namespace {

// Upper case, unknown characters dropped, spaces squeezed.
std::string clean_item(const std::string &line) {
    std::string out;
    for (const auto &tok : tokenize(line)) {
        if (tok == " ") {
            if (!out.empty() && out.back() != ' ') out += ' ';
        } else if (pattern_for(tok)) {
            out += tok;
        }
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

}  // namespace

CustomList load_custom_list(const std::string &path) {
    CustomList l;
    l.path = path;
    const size_t slash = path.rfind('/');
    l.name = path.substr(slash == std::string::npos ? 0 : slash + 1);
    if (l.name.size() > 4 && l.name.compare(l.name.size() - 4, 4, ".txt") == 0) l.name.resize(l.name.size() - 4);
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        const size_t a = line.find_first_not_of(" \t\r");
        if (a == std::string::npos || line[a] == '#') continue;
        const std::string item = clean_item(line);
        if (!item.empty()) l.items.push_back(item);
    }
    return l;
}

bool save_custom_list(const CustomList &list) {
    std::ofstream out(list.path);
    for (const auto &i : list.items) out << i << '\n';
    return static_cast<bool>(out);
}

std::vector<CustomList> load_custom_lists(const std::string &dir) {
    struct stat st;
    if (stat(dir.c_str(), &st) != 0) {
        mkdir(dir.c_str(), 0755);
        std::ofstream ex(dir + "/example.txt");
        ex << "# One word, phrase or callsign per line. Add your own files here.\n"
              "K9MKE\nW1AW\nCQ POTA\nNAME ANDY\nQTH CHICAGO\nRIG IS A CARDPUTER\n";
    }
    std::vector<CustomList> out;
    DIR *d = opendir(dir.c_str());
    if (!d) return out;
    while (dirent *e = readdir(d)) {
        const std::string n = e->d_name;
        if (n.size() > 4 && n.compare(n.size() - 4, 4, ".txt") == 0) out.push_back(load_custom_list(dir + "/" + n));
    }
    closedir(d);
    std::sort(out.begin(), out.end(), [](const CustomList &a, const CustomList &b) { return a.name < b.name; });
    return out;
}

std::string new_list_name(const std::string &dir) {
    for (int i = 1;; ++i) {
        const std::string n = "list " + std::to_string(i);
        struct stat st;
        if (stat((dir + "/" + n + ".txt").c_str(), &st) != 0) return n;
    }
}

}  // namespace morse
