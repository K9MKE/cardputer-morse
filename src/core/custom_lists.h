// SPDX-License-Identifier: GPL-3.0-or-later
// Your own word, phrase and callsign lists: plain text files in
// ~/morse-lists, one item per line (# starts a comment).
#pragma once

#include <string>
#include <vector>

namespace morse {

std::string custom_lists_dir();  // ~/morse-lists, or CM_LISTS_DIR
struct CustomList {
    std::string name;  // file name without .txt
    std::string path;
    std::vector<std::string> items;  // upper case, only characters Morse can send
};
// All lists in `dir`, by name. Creates the folder with an example list the
// first time.
std::vector<CustomList> load_custom_lists(const std::string &dir = custom_lists_dir());
CustomList load_custom_list(const std::string &path);
bool save_custom_list(const CustomList &list);
// A file name not yet used in `dir`: "list 1", "list 2", ...
std::string new_list_name(const std::string &dir = custom_lists_dir());

}  // namespace morse
