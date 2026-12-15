// SPDX-License-Identifier: GPL-3.0-or-later
// A layout self-check for development: finds labels that overlap each
// other or run off the screen. Turned on with CM_CHECK_LAYOUT=1; results go
// to the log as "layout:" lines.
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "core/log.h"
#include "ui/app.h"

namespace ui {

namespace {

struct Seen {
    lv_obj_t *obj;
    lv_area_t vis;   // visible part (clipped by every ancestor)
    lv_area_t full;  // whole label
    std::string text;
};

bool intersect(const lv_area_t &a, const lv_area_t &b, lv_area_t &out) {
    out.x1 = LV_MAX(a.x1, b.x1);
    out.y1 = LV_MAX(a.y1, b.y1);
    out.x2 = LV_MIN(a.x2, b.x2);
    out.y2 = LV_MIN(a.y2, b.y2);
    return out.x1 <= out.x2 && out.y1 <= out.y2;
}

void collect(lv_obj_t *obj, const lv_area_t &clip, std::vector<Seen> &out) {
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) return;
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    lv_area_t vis;
    const bool visible = intersect(a, clip, vis);
    if (lv_obj_check_type(obj, &lv_label_class)) {
        const char *t = lv_label_get_text(obj);
        // Real text extent (a label can be wider than its text).
        if (visible && t && *t && std::strcmp(t, " ") != 0) out.push_back({obj, vis, a, t});
        return;
    }
    if (!visible) return;
    const uint32_t n = lv_obj_get_child_count(obj);
    for (uint32_t i = 0; i < n; ++i) collect(lv_obj_get_child(obj, static_cast<int32_t>(i)), vis, out);
}

std::string shorten(const std::string &s) { return s.size() > 24 ? s.substr(0, 24) + "..." : s; }

}  // namespace

void check_layout(const std::string &where) {
    static std::set<std::string> reported;
    lv_obj_t *scr = lv_screen_active();
    lv_area_t clip;
    lv_obj_get_coords(scr, &clip);
    std::vector<Seen> labels;
    collect(scr, clip, labels);
    for (size_t i = 0; i < labels.size(); ++i) {
        const auto &a = labels[i];
        // Text cut off at the screen edge (not a deliberate ... label).
        if (lv_label_get_long_mode(a.obj) != LV_LABEL_LONG_DOT &&
            (a.full.x2 > clip.x2 || a.full.x1 < clip.x1)) {
            std::string m = where + ": off screen: '" + shorten(a.text) + "'";
            if (reported.insert(m).second) morse::log::info("layout: %s", m.c_str());
        }
        for (size_t j = i + 1; j < labels.size(); ++j) {
            const auto &b = labels[j];
            lv_area_t o;
            if (!intersect(a.vis, b.vis, o)) continue;
            if (lv_area_get_width(&o) < 2 || lv_area_get_height(&o) < 3) continue;
            std::string m = where + ": '" + shorten(a.text) + "' overlaps '" + shorten(b.text) + "'";
            if (reported.insert(m).second) morse::log::info("layout: %s", m.c_str());
        }
    }
}

}  // namespace ui
