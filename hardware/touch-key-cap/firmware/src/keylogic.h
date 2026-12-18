// Key jack logic: which contacts are closed, given how the key is wired.
// Pure C with no hardware access, so it can be unit-tested on a PC.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Which jack conductor is the key's common.
enum { COMMON_AUTO = 0, COMMON_S = 1, COMMON_T = 2, COMMON_R = 3 };

// Contact closures measured on one scan. ts: tip to sleeve, rs: ring to
// sleeve, tr: tip to ring.
typedef struct {
    bool ts, rs, tr;
} closures_t;

// What the plug looks like, for the status register.
enum {
    WIRING_NONE = 0,      // nothing plugged in
    WIRING_SETTLING = 1,  // just plugged in, learning
    WIRING_STEREO = 2,    // three conductors, nothing shorted
    WIRING_MONO = 3,      // ring shorted to sleeve: a 2-conductor plug or key
    WIRING_STUCK = 4,     // a contact was closed at plug-in and has stayed closed
};

typedef struct {
    // settings
    uint8_t common;
    bool swap;
    // state
    bool plugged;
    uint32_t plug_change_ms;
    bool plug_raw;
    uint32_t plugged_at_ms;
    closures_t masked;     // closed at plug-in; ignored until they open
    uint32_t open_since_ms[3];
    closures_t last;
    uint8_t same_count;
    bool dit, dah;
    uint8_t wiring;
} jack_t;

#define JACK_PLUG_DEBOUNCE_MS 50
#define JACK_LEARN_MS 400
#define JACK_UNMASK_MS 50

void jack_init(jack_t *j, uint8_t common, bool swap);
// Feed one plug-detect sample (true = a plug is in).
void jack_plug_sample(jack_t *j, bool plug, uint32_t now_ms);
// Feed one contact scan. Updates j->dit and j->dah.
void jack_scan(jack_t *j, closures_t c, uint32_t now_ms);
// Map closures to dit and dah for a wiring (no masking or debounce).
void jack_decode(uint8_t common, closures_t c, bool *dit, bool *dah);
