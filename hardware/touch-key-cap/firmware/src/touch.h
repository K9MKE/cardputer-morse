// Touch pad detection from TSC counts. A touch adds capacitance, so the count
// drops below the baseline. Pure C, unit-tested on a PC.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t baseline_q8;   // baseline count << 8
    uint16_t count;
    bool present;           // a pad is plugged in (the count is in range)
    bool touched;
    uint8_t run;            // samples in a row past the threshold
    uint16_t cal_n;
    uint32_t cal_sum;
    uint32_t touch_start_ms;
} touch_t;

#define TOUCH_CAL_SAMPLES 32
#define TOUCH_STUCK_MS 30000   // a "touch" this long is drift: recalibrate
#define TOUCH_MIN_COUNT 50     // below this the electrode is shorted or missing

void touch_init(touch_t *t);
void touch_recalibrate(touch_t *t);
// thr_on and thr_off are in tenths of a percent of the baseline.
// error: the acquisition hit the maximum count (no pad plugged in).
bool touch_update(touch_t *t, uint16_t count, bool error, uint32_t now_ms,
                  uint8_t thr_on, uint8_t thr_off);
uint16_t touch_baseline(const touch_t *t);
