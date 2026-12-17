// Host tests for the jack wiring logic and touch detection: make test
#include <assert.h>
#include <stdio.h>

#include "keylogic.h"
#include "touch.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static uint32_t t;
static void plug_in(jack_t *j) {
    for (int i = 0; i < 10; i++) jack_plug_sample(j, true, t += 10);
}
static void scan(jack_t *j, closures_t c, int ms) {
    for (int i = 0; i < ms * 3; i++) {
        t += (i % 3 == 0);
        jack_scan(j, c, t);
    }
}

int main(void) {
    jack_t j;
    closures_t open = {0}, ts = {1, 0, 0}, rs = {0, 1, 0}, tr = {0, 0, 1}, both = {1, 1, 0};

    // Standard paddle, sleeve common
    jack_init(&j, COMMON_AUTO, false);
    scan(&j, ts, 5);
    CHECK(!j.dit);                      // nothing plugged in: ignored
    plug_in(&j);
    scan(&j, open, 500);
    CHECK(j.wiring == WIRING_STEREO);
    scan(&j, ts, 2);  CHECK(j.dit && !j.dah);
    scan(&j, rs, 2);  CHECK(!j.dit && j.dah);
    scan(&j, both, 2); CHECK(j.dit && j.dah);
    scan(&j, open, 2); CHECK(!j.dit && !j.dah);

    // A lone tip-to-ring contact (key wired across tip and ring) is dit
    scan(&j, tr, 2);  CHECK(j.dit && !j.dah);

    // Swap
    jack_init(&j, COMMON_S, true);
    plug_in(&j);
    scan(&j, open, 500);
    scan(&j, ts, 2);  CHECK(!j.dit && j.dah);

    // Mono plug: ring shorted to sleeve all the time. Straight key on the tip.
    jack_init(&j, COMMON_AUTO, false);
    plug_in(&j);
    scan(&j, rs, 600);
    CHECK(j.wiring == WIRING_MONO);
    CHECK(!j.dah);
    scan(&j, both, 2); CHECK(j.dit && !j.dah);
    scan(&j, rs, 2);   CHECK(!j.dit && !j.dah);

    // Paddle held while plugging in: ignored until released, then works
    jack_init(&j, COMMON_AUTO, false);
    plug_in(&j);
    scan(&j, ts, 600);
    CHECK(!j.dit && j.wiring == WIRING_STUCK);
    scan(&j, open, 100);
    CHECK(j.wiring == WIRING_STEREO);
    scan(&j, ts, 2);  CHECK(j.dit);

    // Common on the tip: contacts on ring (tr) and sleeve (ts)
    jack_init(&j, COMMON_T, false);
    plug_in(&j);
    scan(&j, open, 500);
    scan(&j, tr, 2);  CHECK(j.dit && !j.dah);
    scan(&j, ts, 2);  CHECK(!j.dit && j.dah);

    // Common on the ring
    jack_init(&j, COMMON_R, false);
    plug_in(&j);
    scan(&j, open, 500);
    scan(&j, tr, 2);  CHECK(j.dit && !j.dah);
    scan(&j, rs, 2);  CHECK(!j.dit && j.dah);

    // Unplugging clears everything
    for (int i = 0; i < 10; i++) jack_plug_sample(&j, false, t += 10);
    scan(&j, tr, 2);  CHECK(!j.dit && !j.dah && j.wiring == WIRING_NONE);

    // A one-scan glitch does not key
    jack_init(&j, COMMON_AUTO, false);
    plug_in(&j);
    scan(&j, open, 500);
    jack_scan(&j, ts, t);
    jack_scan(&j, open, t);
    CHECK(!j.dit);

    // Touch: calibrate, touch (count drops 5 %), release, drift, missing pad
    touch_t p;
    touch_init(&p);
    uint32_t ms = 0;
    for (int i = 0; i < 40; i++) touch_update(&p, 2000, false, ms++, 25, 15);
    CHECK(p.present && !p.touched && touch_baseline(&p) == 2000);
    touch_update(&p, 1900, false, ms++, 25, 15);
    CHECK(!p.touched);                          // needs two samples
    touch_update(&p, 1900, false, ms++, 25, 15);
    CHECK(p.touched);
    touch_update(&p, 1990, false, ms++, 25, 15);
    touch_update(&p, 1990, false, ms++, 25, 15);
    CHECK(!p.touched);
    for (int i = 0; i < 20000; i++) touch_update(&p, 1980, false, ms++, 25, 15);   // slow drift down 1 %
    CHECK(!p.touched && touch_baseline(&p) < 1990);
    for (int i = 0; i < 400; i++) touch_update(&p, 2100, false, ms++, 25, 15);     // and up
    CHECK(touch_baseline(&p) > 2080);
    touch_update(&p, 16383, true, ms++, 25, 15);
    CHECK(!p.present && !p.touched);

    // Release threshold set above the touch threshold: no chattering
    touch_init(&p);
    for (int i = 0; i < 40; i++) touch_update(&p, 2000, false, ms++, 10, 15);
    int changes = 0;
    bool prev = false;
    for (int i = 0; i < 100; i++) {
        touch_update(&p, 1975, false, ms++, 10, 15);
        if (p.touched != prev) changes++;
        prev = p.touched;
    }
    CHECK(changes == 1 && p.touched);

    printf(fails ? "%d checks failed\n" : "all key logic tests passed\n", fails);
    return fails != 0;
}
