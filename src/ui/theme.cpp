// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/theme.h"

namespace ui {

namespace color {
lv_color_t bg() { return lv_color_hex(0x0B0F14); }
lv_color_t panel() { return lv_color_hex(0x161C24); }
lv_color_t bar() { return lv_color_hex(0x05070A); }
lv_color_t text() { return lv_color_hex(0xF2F4F7); }
lv_color_t muted() { return lv_color_hex(0x8A96A6); }
lv_color_t accent() { return lv_color_hex(0xFFB000); }
lv_color_t good() { return lv_color_hex(0x3DD68C); }
lv_color_t bad() { return lv_color_hex(0xFF5C5C); }
}  // namespace color

namespace font {
const lv_font_t *small() { return &lv_font_montserrat_12; }
const lv_font_t *body() { return &lv_font_montserrat_14; }
const lv_font_t *title() { return &lv_font_montserrat_16; }
const lv_font_t *large() { return &lv_font_montserrat_20; }
const lv_font_t *xlarge() { return &lv_font_montserrat_28; }
const lv_font_t *huge() { return &lv_font_montserrat_48; }
}  // namespace font

lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *f, lv_color_t c) {
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, c, 0);
    return l;
}

void set_focused(lv_obj_t *panel, bool focused) {
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(panel, 6, 0);
    if (focused) {
        lv_obj_set_style_bg_color(panel, lv_color_mix(color::accent(), color::panel(), 48), 0);
        lv_obj_set_style_border_color(panel, color::accent(), 0);
        lv_obj_set_style_border_width(panel, 2, 0);
    } else {
        lv_obj_set_style_bg_color(panel, color::panel(), 0);
        lv_obj_set_style_border_color(panel, color::panel(), 0);
        lv_obj_set_style_border_width(panel, 2, 0);
    }
}

}  // namespace ui
