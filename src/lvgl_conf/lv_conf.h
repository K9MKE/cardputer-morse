/* SPDX-License-Identifier: GPL-3.0-or-later
 * LVGL configuration for Cardputer Morse.
 * Based on M5Stack's CardputerZero LVGL example settings.
 * Anything not set here takes LVGL's default from lv_conf_internal.h. */
#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>

#define LV_COLOR_DEPTH            16
#define LV_MEM_SIZE               (256U * 1024U)
#define LV_USE_STDLIB_MALLOC      LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_STRING      LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_SPRINTF     LV_STDLIB_BUILTIN
#define LV_DEF_REFR_PERIOD        16
#define LV_USE_DRAW_SW_ASM        LV_DRAW_SW_ASM_NONE
#define LV_USE_LOG                0
#define LV_USE_SNAPSHOT           1

#if defined(CM_DEVICE)
  #define LV_USE_LINUX_FBDEV      1
  #define LV_LINUX_FBDEV_BSD      0
  #define LV_USE_EVDEV            0
  #define LV_USE_SDL              0
#else
  #define LV_USE_LINUX_FBDEV      0
  #define LV_USE_EVDEV            0
  #define LV_USE_SDL              1
  #define LV_SDL_INCLUDE_PATH     <SDL2/SDL.h>
  #define LV_SDL_RENDER_MODE      LV_DISPLAY_RENDER_MODE_DIRECT
  #define LV_SDL_BUF_COUNT        1
  #define LV_SDL_FULLSCREEN       0
  #define LV_SDL_DIRECT_EXIT      1
#endif

#define LV_FONT_MONTSERRAT_12     1
#define LV_FONT_MONTSERRAT_14     1
#define LV_FONT_MONTSERRAT_16     1
#define LV_FONT_MONTSERRAT_20     1
#define LV_FONT_MONTSERRAT_28     1
#define LV_FONT_MONTSERRAT_48     1
#define LV_FONT_DEFAULT           &lv_font_montserrat_14

#define LV_USE_DEMO_WIDGETS       0
#define LV_USE_DEMO_BENCHMARK     0

#endif /* LV_CONF_H */
