#include "keylogic.h"

void jack_init(jack_t *j, uint8_t common, bool swap) {
    *j = (jack_t){0};
    j->common = common;
    j->swap = swap;
}

void jack_decode(uint8_t common, closures_t c, bool *dit, bool *dah) {
    switch (common) {
    case COMMON_T:  // contacts on ring and sleeve
        *dit = c.tr;
        *dah = c.ts;
        break;
    case COMMON_R:  // contacts on tip and sleeve
        *dit = c.tr;
        *dah = c.rs;
        break;
    case COMMON_S:
        *dit = c.ts;
        *dah = c.rs;
        break;
    default:  // AUTO: sleeve common, plus a lone tip-to-ring contact counts as dit
        *dit = c.ts || (c.tr && !c.rs);
        *dah = c.rs;
        break;
    }
}

void jack_plug_sample(jack_t *j, bool plug, uint32_t now_ms) {
    if (plug != j->plug_raw) {
        j->plug_raw = plug;
        j->plug_change_ms = now_ms;
        return;
    }
    if (plug == j->plugged || now_ms - j->plug_change_ms < JACK_PLUG_DEBOUNCE_MS) return;
    j->plugged = plug;
    j->plugged_at_ms = now_ms;
    j->masked = (closures_t){0};
    j->dit = j->dah = false;
    j->wiring = plug ? WIRING_SETTLING : WIRING_NONE;
}

static void unmask(bool *masked, bool closed, uint32_t *open_since, uint32_t now_ms) {
    if (!*masked) return;
    if (closed) {
        *open_since = now_ms;
    } else if (now_ms - *open_since >= JACK_UNMASK_MS) {
        *masked = false;
    }
}

void jack_scan(jack_t *j, closures_t c, uint32_t now_ms) {
    if (!j->plugged) {
        j->dit = j->dah = false;
        return;
    }
    // Two scans in a row must agree (contact bounce and plug blips).
    if (c.ts == j->last.ts && c.rs == j->last.rs && c.tr == j->last.tr) {
        if (j->same_count < 255) j->same_count++;
    } else {
        j->same_count = 0;
        j->last = c;
    }
    if (j->same_count < 1) return;

    if (now_ms - j->plugged_at_ms < JACK_LEARN_MS) {
        // Learning: anything closed now is treated as part of the plug, not a key press.
        if (c.ts) j->masked.ts = true, j->open_since_ms[0] = now_ms;
        if (c.rs) j->masked.rs = true, j->open_since_ms[1] = now_ms;
        if (c.tr) j->masked.tr = true, j->open_since_ms[2] = now_ms;
        j->dit = j->dah = false;
        return;
    }
    unmask(&j->masked.ts, c.ts, &j->open_since_ms[0], now_ms);
    unmask(&j->masked.rs, c.rs, &j->open_since_ms[1], now_ms);
    unmask(&j->masked.tr, c.tr, &j->open_since_ms[2], now_ms);
    if (j->masked.rs) j->wiring = WIRING_MONO;
    else if (j->masked.ts || j->masked.tr) j->wiring = WIRING_STUCK;
    else j->wiring = WIRING_STEREO;

    closures_t live = {c.ts && !j->masked.ts, c.rs && !j->masked.rs, c.tr && !j->masked.tr};
    // In AUTO, a tip-to-ring reading is only real if ring-to-sleeve isn't
    // closed (with both closed, the ring follows the tip through the sleeve).
    if (j->common == COMMON_AUTO && c.rs) live.tr = false;
    bool dit, dah;
    jack_decode(j->common, live, &dit, &dah);
    if (j->swap) {
        bool t = dit;
        dit = dah;
        dah = t;
    }
    j->dit = dit;
    j->dah = dah;
}
