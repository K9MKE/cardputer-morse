#include "touch.h"

void touch_init(touch_t *t) { *t = (touch_t){0}; }

void touch_recalibrate(touch_t *t) {
    t->cal_n = 0;
    t->cal_sum = 0;
    t->touched = false;
    t->run = 0;
}

uint16_t touch_baseline(const touch_t *t) { return (uint16_t)(t->baseline_q8 >> 8); }

bool touch_update(touch_t *t, uint16_t count, bool error, uint32_t now_ms,
                  uint8_t thr_on, uint8_t thr_off) {
    t->count = count;
    if (error || count < TOUCH_MIN_COUNT) {
        t->present = false;
        t->touched = false;
        touch_recalibrate(t);
        return false;
    }
    if (t->cal_n < TOUCH_CAL_SAMPLES) {
        t->cal_sum += count;
        if (++t->cal_n == TOUCH_CAL_SAMPLES) {
            t->baseline_q8 = (t->cal_sum / TOUCH_CAL_SAMPLES) << 8;
            t->present = true;
        }
        return false;
    }
    int32_t base = (int32_t)(t->baseline_q8 >> 8);
    int32_t delta = base - (int32_t)count;          // > 0 when touched
    int32_t on = base * thr_on / 1000, off = base * thr_off / 1000;
    if (on < 2) on = 2;
    if (off >= on) off = on - 1;   // release must sit below the touch threshold
    if (off < 1) off = 1;

    if (!t->touched) {
        if (delta > on) {
            if (++t->run >= 2) {
                t->touched = true;
                t->run = 0;
                t->touch_start_ms = now_ms;
            }
        } else {
            t->run = 0;
            // Track slow drift while untouched: quickly upward (less
            // capacitance), slowly downward, and not when close to a touch.
            int32_t diff = ((int32_t)count << 8) - (int32_t)t->baseline_q8;
            if (diff > 0) t->baseline_q8 += diff >> 5;
            else if (delta < off) t->baseline_q8 += diff >> 11;
        }
    } else {
        if (delta < off) {
            if (++t->run >= 2) {
                t->touched = false;
                t->run = 0;
            }
        } else {
            t->run = 0;
        }
        if (now_ms - t->touch_start_ms > TOUCH_STUCK_MS) touch_recalibrate(t);
    }
    return t->touched;
}
