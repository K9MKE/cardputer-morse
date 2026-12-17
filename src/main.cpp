// SPDX-License-Identifier: GPL-3.0-or-later
// Cardputer Morse: entry point.
//
//   cardputer-morse                      run the app
//   cardputer-morse --snapshot NAME FILE render one screen to a PPM image
//                                        without a display; used for the
//                                        user guide and store screenshots.
//                                        Names: see run_snapshot().
#include <unistd.h>

#include <csignal>
#include <cstdio>
#include <cstring>
#include <string>

#include "core/audio_engine.h"
#include "core/log.h"
#include "core/settings.h"
#include "lvgl.h"
#include "platform/platform.h"
#include "ui/app.h"
#include "ui/theme.h"

#if defined(CM_DEVICE)
#include "src/drivers/display/fb/lv_linux_fbdev.h"
#endif

namespace {

volatile std::sig_atomic_t g_stop = 0;
void on_signal(int) { g_stop = 1; }

uint32_t tick_cb() { return ui::App::millis(); }

// ---- headless snapshot -------------------------------------------------
void null_flush(lv_display_t *d, const lv_area_t *, uint8_t *) { lv_display_flush_ready(d); }

bool write_ppm(lv_draw_buf_t *buf, const char *path) {
    FILE *f = std::fopen(path, "wb");
    if (!f) return false;
    const int w = buf->header.w, h = buf->header.h, stride = buf->header.stride;
    std::fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int y = 0; y < h; ++y) {
        const uint8_t *row = buf->data + y * stride;
        for (int x = 0; x < w; ++x) {
            // LVGL RGB888 is stored B, G, R.
            const uint8_t px[3] = {row[x * 3 + 2], row[x * 3 + 1], row[x * 3 + 0]};
            std::fwrite(px, 1, 3, f);
        }
    }
    std::fclose(f);
    return true;
}

int run_snapshot(const std::string &name, const char *path) {
    lv_display_t *disp = lv_display_create(ui::kScreenW, ui::kScreenH);
    static uint8_t buf[ui::kScreenW * ui::kScreenH * 2];
    lv_display_set_buffers(disp, buf, nullptr, sizeof(buf), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(disp, null_flush);

    morse::Settings settings;
    morse::AudioEngine engine;
    ui::App app(engine, settings, "");
    app.load_data("data", "");
    app.init();
    app.set_paddle_status("Paddle on Grove");
    app.push(ui::make_home_screen());
    if (name == "learn" || name == "send" || name == "practice" || name == "listen" || name == "decode") {
        app.push(ui::make_menu_screen(name));
    }
    if (name == "lessons") app.push(ui::make_lesson_picker());
    if (name == "progress") {
        // Sample answers, so the table has something to show.
        const struct { const char *sym; int ok, miss, ms; } demo[] = {
            {"K", 18, 1, 620}, {"M", 17, 2, 700}, {"U", 12, 4, 980}, {"R", 14, 1, 760}, {"E", 9, 0, 450}};
        for (const auto &d : demo) {
            for (int i = 0; i < d.ok; ++i) app.progress().record(d.sym, true, d.ms);
            for (int i = 0; i < d.miss; ++i) app.progress().record(d.sym, false, d.ms * 2);
        }
        app.push(ui::make_progress_screen());
    }
    if (name == "copy") app.push(ui::make_copy_screen());
    if (name == "hearpress") app.push(ui::make_drill_screen(ui::DrillMode::HearPress, ui::Pool::Koch));
    if (name == "newchar") app.push(ui::make_drill_screen(ui::DrillMode::NewChar, ui::Pool::Koch));
    if (name == "sendpractice") app.push(ui::make_drill_screen(ui::DrillMode::Send, ui::Pool::Common));
    if (name == "decodenow") app.push(ui::make_decode_screen());
    if (name == "potaqso") app.push(ui::make_pota_listen_screen());
    if (name == "potacopy") app.push(ui::make_exchange_screen(false, "pota"));
    if (name == "fist") app.push(ui::make_fist_screen());
    if (name == "qso") app.push(ui::make_qso_sim_screen(true));
    if (name == "sprint") app.push(ui::make_sprint_screen());
    if (name == "lists") app.push(ui::make_custom_lists_screen("practice"));
    if (name == "settingsound") app.push(ui::make_settings_group("Sound"));
    if (name == "bluetooth") app.push(ui::make_bluetooth_screen());
    if (name == "station") app.push(ui::make_station_screen());
    if (name == "exchanges") app.push(ui::make_exchange_types_screen());
    if (name == "settings") app.push(ui::make_settings_screen());
    if (name == "freekey") {
        app.push(ui::make_menu_screen("send"));
        app.push(ui::make_free_keying_screen());
        ui::free_keying_append(app.top(), "CQ CQ DE K9MKE K9MKE K");
    }
    if (name == "about") {
        morse::log::info("Cardputer Morse starting");
        morse::log::info("audio: default, buffer 480, period 120 frames");
        app.push(ui::make_settings_screen());
        app.push(ui::make_about_screen());
    }
    if (name == "home-right") {
        platform::KeyEvent ev;
        ev.key = platform::K_RIGHT;
        app.handle_key(ev);
    }
    for (int i = 0; i < 5; ++i) lv_timer_handler();
    lv_draw_buf_t *snap = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB888);
    if (!snap) {
        std::fprintf(stderr, "snapshot failed\n");
        return 1;
    }
    bool ok = write_ppm(snap, path);
    lv_draw_buf_destroy(snap);
    return ok ? 0 : 1;
}

}  // namespace

int main(int argc, char **argv) {
    lv_init();
    lv_tick_set_cb(tick_cb);

    if (argc == 4 && std::strcmp(argv[1], "--snapshot") == 0) return run_snapshot(argv[2], argv[3]);

    morse::log::init();
#ifndef CM_VERSION
#define CM_VERSION "dev"
#define CM_GIT_REV "unknown"
#endif
    morse::log::info("Cardputer Morse %s (%s) starting", CM_VERSION, CM_GIT_REV);
    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);

#if defined(CM_DEVICE)
    lv_display_t *disp = lv_linux_fbdev_create();
    if (!disp) {
        morse::log::info("display: lv_linux_fbdev_create failed");
        return 1;
    }
    lv_linux_fbdev_set_file(disp, "/dev/fb0");
#else
    lv_display_t *disp = lv_sdl_window_create(ui::kScreenW, ui::kScreenH);
    lv_sdl_window_set_zoom(disp, 3);
#endif
    (void)disp;

    morse::Settings settings;
    const std::string settings_path = morse::Settings::default_path();
    if (settings.load(settings_path)) {
        morse::log::info("settings: loaded %s", settings_path.c_str());
    } else {
        morse::log::info("settings: using defaults (%s not found)", settings_path.c_str());
    }
    morse::log::set_debug(settings.debug_logging);

    morse::AudioEngine engine;
    auto audio = platform::make_audio_out(engine);
    audio->set_buffer_ms(settings.audio_buffer_ms);
    const bool audio_ok = audio->start();

    auto capture = platform::make_audio_in();  // opened by the decode screen
    auto keys = platform::make_key_source(engine);
    auto paddle = platform::make_paddle_in(engine);
    std::string paddle_status = "Paddle: Ctrl keys";
    int paddle_input = settings.key_input;
    auto start_paddle = [&] {
        int dit = 14, dah = 15;
        morse::key_input_lines(paddle_input, dit, dah);
        paddle->set_lines(dit, dah, paddle_input == 1 ? "key cap" : "Grove");
        paddle->start();
        paddle_status = paddle->status();
    };
    if (paddle) start_paddle();

    ui::App app(engine, settings, settings_path);
    app.set_audio_name(audio_ok ? audio->name() : "No audio");
    app.set_paddle_status(paddle_status);
    app.set_key_source(keys.get());
    app.set_audio_in(capture.get());
    app.set_audio_out(audio.get());
    app.load_data(morse::find_data_dir(), morse::Progress::default_path());
    app.init();
    app.push(ui::make_home_screen());
    app.reconnect_bluetooth();

    while (!g_stop && !app.quit_requested()) {
        platform::KeyEvent ev;
        while (keys->poll(ev)) app.handle_key(ev);
        app.tick();
        // Settings > Key input changed: reopen the paddle on the new pins.
        if (paddle && settings.key_input != paddle_input) {
            paddle->stop();
            engine.set_paddles(false, false);
            paddle_input = settings.key_input;
            start_paddle();
            app.set_paddle_status(paddle_status);
        }
        uint32_t idle = lv_timer_handler();
        if (idle > 5) idle = 5;
        usleep(idle * 1000);
    }

    settings.save(settings_path);
    morse::log::info("exiting");
    if (paddle) paddle->stop();
    capture->stop();
    audio->stop();
    return 0;
}
