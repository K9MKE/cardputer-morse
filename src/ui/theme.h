// SPDX-License-Identifier: GPL-3.0-or-later
// Colours, fonts and small widget helpers shared by every screen.
#pragma once

#include "lvgl.h"

namespace ui {

constexpr int kScreenW = 320;
constexpr int kScreenH = 170;
constexpr int kStatusH = 18;
constexpr int kHintH = 16;
constexpr int kContentH = kScreenH - kStatusH - kHintH;  // 136

namespace color {
lv_color_t bg();        // page background
lv_color_t panel();     // tiles and rows
lv_color_t bar();       // status and hint bars
lv_color_t text();      // primary text
lv_color_t muted();     // secondary text
lv_color_t accent();    // focus, highlights (amber)
lv_color_t good();      // correct answers
lv_color_t bad();       // wrong answers
}  // namespace color

namespace font {
const lv_font_t *small();   // 12
const lv_font_t *body();    // 14
const lv_font_t *title();   // 16
const lv_font_t *large();   // 20
const lv_font_t *xlarge();  // 28
const lv_font_t *huge();    // 48
}  // namespace font

// A plain container with no padding, border or scrolling.
lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h);

// A label with font and colour set.
lv_obj_t *label(lv_obj_t *parent, const char *text, const lv_font_t *f, lv_color_t c);

// Style a panel as focused or not (accent border and tint).
void set_focused(lv_obj_t *panel, bool focused);

}  // namespace ui
