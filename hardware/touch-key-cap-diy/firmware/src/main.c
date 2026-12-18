// Touch key cap firmware, hand-solder version (WCH CH32V003A4M6, SOP-16).
//
// Reads the key jack and the two touch pads and drives three open-drain
// lines to the CardputerZero's header, so the app sees a plain paddle:
//   PD4 -> G26 dit, PD5 -> G23 dah (low = pressed), PD6 -> G22 (low = key plugged in).
// Settings and status over I2C at 0x5B, with the same registers as the
// factory-assembled cap (see README).
//
// Jack: tip PC3, ring PC4, sleeve PC6, tip and ring switches together on PC7.
// Touch: front pad (dit) PA2 / ADC A0, back pad (dah) PA1 / ADC A1.
// LED PC0 (low = on). I2C1 on PC1 (SDA) / PC2 (SCL). PD1 is the debug pin.
#include <stdbool.h>
#include <stdint.h>

#include "ch32v003.h"
#include "keylogic.h"
#include "touch.h"
#include "touchadc.h"

#define FW_VERSION 1
#define I2C_ADDR 0x5B
#define HCLK 48000000u
#define TICK_HZ 10000u          // SysTick rate: 100 us
#define SETTLE_TICKS 2          // after changing which jack pin is driven
#define TOUCH_TICKS 5           // read the pads every 0.5 ms

// ------------------------------------------------------------------ settings
// Kept in the last 64-byte flash page (the linker script leaves it free).
#define CFG_ADDR 0x08003FC0u
#define CFG_MAGIC 0x4B43u       // "KC"
enum { FLAG_JACK_SWAP = 1, FLAG_TOUCH_SWAP = 2, FLAG_TOUCH_ON = 4, FLAG_JACK_ON = 8, FLAG_LED_ON = 16 };
typedef struct {
    uint16_t magic;
    uint8_t common, flags, thr_on, thr_off, reserved[2];
    uint16_t check;
    uint16_t pad;
} cfg_t;
static cfg_t cfg;
// Save requests are counted: 0x1F reads 0xA5 until a save has covered the
// latest request, so one that arrives during a save isn't lost.
static volatile uint8_t save_req, save_done;
static const cfg_t cfg_default = {CFG_MAGIC, COMMON_AUTO, FLAG_TOUCH_ON | FLAG_JACK_ON | FLAG_LED_ON, 25, 15, {0, 0}, 0, 0};

static uint16_t cfg_sum(const cfg_t *c) {
    const uint8_t *p = (const uint8_t *)c;
    uint16_t s = 0x1D0F;
    for (unsigned i = 0; i < 8; i++) s = (uint16_t)((s << 5) ^ (s >> 11) ^ p[i]);
    return s;
}

static void cfg_load(void) {
    const cfg_t *f = (const cfg_t *)CFG_ADDR;
    if (f->magic == CFG_MAGIC && f->check == cfg_sum(f) && f->common <= COMMON_R) cfg = *f;
    else cfg = cfg_default;
}

static void flash_wait(void) { while (FLASH_STATR & FLASH_STATR_BSY) {} }

// Returns the save request the snapshot covers.
static uint8_t cfg_save(void) {
    // Snapshot the settings with interrupts off for a moment, so an I2C write
    // can't change them between the checksum and the programming.
    static union { cfg_t c; uint32_t w[16]; } snap;
    irq_off();
    snap.c = cfg;
    uint8_t req = save_req;
    irq_on();
    for (unsigned i = sizeof(cfg_t) / 4; i < 16; i++) snap.w[i] = 0xFFFFFFFFu;
    snap.c.magic = CFG_MAGIC;
    snap.c.check = cfg_sum(&snap.c);

    FLASH_KEYR = FLASH_KEY1;
    FLASH_KEYR = FLASH_KEY2;
    FLASH_MODEKEYR = FLASH_KEY1;            // fast (64-byte page) mode
    FLASH_MODEKEYR = FLASH_KEY2;
    FLASH_CTLR = FLASH_CTLR_PAGE_ER;
    FLASH_ADDR = CFG_ADDR;
    FLASH_CTLR = FLASH_CTLR_PAGE_ER | FLASH_CTLR_STRT;
    flash_wait();
    FLASH_CTLR = FLASH_CTLR_PAGE_PG;
    FLASH_CTLR = FLASH_CTLR_PAGE_PG | FLASH_CTLR_BUF_RST;
    FLASH_ADDR = CFG_ADDR;
    flash_wait();
    volatile uint32_t *dst = (volatile uint32_t *)CFG_ADDR;
    for (unsigned i = 0; i < 16; i++) {
        dst[i] = snap.w[i];
        FLASH_CTLR = FLASH_CTLR_PAGE_PG | FLASH_CTLR_BUF_LOAD;
        flash_wait();
    }
    FLASH_CTLR = FLASH_CTLR_PAGE_PG | FLASH_CTLR_STRT;
    flash_wait();
    FLASH_STATR = FLASH_STATR_EOP;
    FLASH_CTLR = FLASH_CTLR_LOCK | FLASH_CTLR_FLOCK;
    return req;
}

// ------------------------------------------------------------------ time
// Both counters wrap; every comparison is a subtraction, so wrapping is harmless.
static volatile uint32_t ticks, ms_count;
void __attribute__((interrupt)) SysTick_Handler(void) {
    static uint8_t sub;
    STK_SR = 0;
    ticks++;
    if (++sub >= TICK_HZ / 1000u) {
        sub = 0;
        ms_count++;
    }
}
static uint32_t now_ms(void) { return ms_count; }

// ------------------------------------------------------------------ GPIO helpers
static void pin_mode(gpio_t *g, unsigned pin, unsigned mode) {
    g->CFGLR = (g->CFGLR & ~(0xFu << (4 * pin))) | (mode << (4 * pin));
}
static bool pin_read(gpio_t *g, unsigned pin) { return (g->INDR >> pin) & 1u; }
static void pin_write(gpio_t *g, unsigned pin, bool high) { g->BSHR = high ? (1u << pin) : (1u << (pin + 16)); }

// Jack pins, all on port C
enum { J_T, J_R, J_S, J_SW, J_COUNT };
static const uint8_t jack_pin[J_COUNT] = {[J_T] = 3, [J_R] = 4, [J_S] = 6, [J_SW] = 7};

// Drive the pins in `low_mask` low; every other jack pin is an input with pull-up.
static void jack_drive(unsigned low_mask) {
    for (unsigned i = 0; i < J_COUNT; i++) {
        unsigned p = jack_pin[i];
        if (low_mask & (1u << i)) {
            pin_write(GPIOC, p, false);
            pin_mode(GPIOC, p, PIN_OUT_OD);
        } else {
            pin_write(GPIOC, p, true);
            pin_mode(GPIOC, p, PIN_IN_PULL);
        }
    }
}
static bool jack_low(unsigned i) { return !pin_read(GPIOC, jack_pin[i]); }

// ------------------------------------------------------------------ state
static jack_t jack;
static touch_t touch_front, touch_back;
static bool out_dit, out_dah;
static volatile uint8_t cmd_pending;

// ------------------------------------------------------------------ I2C registers
// 0x00 ID 'K'          0x01 firmware version   0x02 status          0x03 wiring
// 0x04 front count lo  0x05 hi                 0x06 front baseline lo/hi (0x06, 0x07)
// 0x08 back count lo/hi (0x08, 0x09)           0x0A back baseline lo/hi
// 0x10 common (0 auto, 1 sleeve, 2 tip, 3 ring)  0x11 flags  0x12 touch on, 0.1 %  0x13 touch off
// 0x1F command: 0xA5 save settings, 0x5A load defaults, 0xC1 recalibrate touch
// Status bits: 0 plugged, 1 jack dit, 2 jack dah, 3 front touched, 4 back touched,
// 5 dit out, 6 dah out, 7 touch pads present (both).
static volatile uint8_t i2c_ptr, i2c_tx_ptr, i2c_wptr;
static volatile bool i2c_first;

// 16-bit registers are latched when their low byte is read, so the high
// byte that follows comes from the same measurement. A read that starts at
// a high byte gets the current word.
static uint16_t reg_latch;
static uint8_t reg_latch_r = 0xFF;      // low-byte register of the latched word

static uint8_t reg_read(uint8_t r) {
    uint16_t v;
    switch (r) {
    case 0x00: return 'K';
    case 0x01: return FW_VERSION;
    case 0x02:
        return (uint8_t)(jack.plugged | jack.dit << 1 | jack.dah << 2 | touch_front.touched << 3 |
                         touch_back.touched << 4 | out_dit << 5 | out_dah << 6 |
                         (touch_front.present && touch_back.present) << 7);
    case 0x03: return jack.wiring;
    case 0x04: case 0x05: v = touch_front.count; break;
    case 0x06: case 0x07: v = touch_baseline(&touch_front); break;
    case 0x08: case 0x09: v = touch_back.count; break;
    case 0x0A: case 0x0B: v = touch_baseline(&touch_back); break;
    case 0x10: return cfg.common;
    case 0x11: return cfg.flags;
    case 0x12: return cfg.thr_on;
    case 0x13: return cfg.thr_off;
    case 0x1F: return save_req != save_done ? 0xA5 : 0;
    default: return 0;
    }
    if (r & 1) {
        if (reg_latch_r == (uint8_t)(r - 1)) v = reg_latch;
        reg_latch_r = 0xFF;
        return (uint8_t)(v >> 8);
    }
    reg_latch = v;
    reg_latch_r = r;
    return (uint8_t)v;
}

static void reg_write(uint8_t r, uint8_t v) {
    switch (r) {
    case 0x10: if (v <= COMMON_R) cfg.common = v; break;
    case 0x11: cfg.flags = v; break;
    case 0x12: if (v) cfg.thr_on = v; break;
    case 0x13: if (v) cfg.thr_off = v; break;
    case 0x1F:
        if (v == 0xA5) save_req++;              // busy from the moment it's accepted
        else cmd_pending = v;
        break;
    default: break;
    }
}

// The CH32V003's I2C is the STM32F1 kind: as a slave it holds SCL low after
// the address and each byte until this handler has run. The handler is the
// highest-priority interrupt and does very little, so the hold is a couple
// of microseconds.
void __attribute__((interrupt)) I2C1_EV_IRQHandler(void) {
    uint16_t s1 = I2C_STAR1;
    if (s1 & I2C_STAR1_ADDR) {
        uint16_t s2 = I2C_STAR2;            // reading STAR1 then STAR2 clears ADDR
        if (s2 & I2C_STAR2_TRA) {
            reg_latch_r = 0xFF;             // a new read never uses an older read's latch
            i2c_tx_ptr = i2c_ptr;
        } else {
            i2c_first = true;
        }
    }
    if (s1 & I2C_STAR1_RXNE) {
        uint8_t b = (uint8_t)I2C_DATAR;
        if (i2c_first) {
            i2c_first = false;
            i2c_ptr = i2c_wptr = b;
        } else {
            reg_write(i2c_wptr, b);
            i2c_wptr++;
        }
    }
    if ((s1 & I2C_STAR1_TXE) && (I2C_STAR2 & I2C_STAR2_TRA)) I2C_DATAR = reg_read(i2c_tx_ptr++);
    if (s1 & I2C_STAR1_STOPF) {
        I2C_CTLR1 = I2C_CTLR1;              // reading STAR1 then writing CTLR1 clears STOPF
        i2c_first = false;
    }
}

void __attribute__((interrupt)) I2C1_ER_IRQHandler(void) {
    // AF is the master's NACK at the end of every read; the rest are bus errors.
    I2C_STAR1 = (uint16_t)~(I2C_STAR1_BERR | I2C_STAR1_ARLO | I2C_STAR1_AF | I2C_STAR1_OVR);
}

// ------------------------------------------------------------------ init
static void clock_init(void) {
    FLASH_ACTLR = 1;                        // one wait state above 24 MHz
    RCC_CFGR0 = 0;                          // HCLK = SYSCLK, PLL source HSI x 2
    RCC_CTLR |= RCC_PLLON;
    while (!(RCC_CTLR & RCC_PLLRDY)) {}
    RCC_CFGR0 = (RCC_CFGR0 & ~RCC_SW_MASK) | RCC_SW_PLL;
    while ((RCC_CFGR0 & RCC_SWS_MASK) != RCC_SWS_PLL) {}
    STK_CNT = 0;
    STK_CMP = HCLK / TICK_HZ - 1;
    STK_CTLR = 0xF;                         // enable, interrupt, HCLK, reload on compare
    PFIC_IPRIOR(IRQ_SYSTICK) = 0x80;        // below I2C
    irq_enable(IRQ_SYSTICK);
}

static void gpio_init(void) {
    RCC_APB2PCENR |= RCC_APB2_AFIO | RCC_APB2_IOPA | RCC_APB2_IOPC | RCC_APB2_IOPD;
    // Outputs to the device: open drain, released (high-Z) at start
    for (unsigned p = 4; p <= 6; p++) {
        pin_write(GPIOD, p, true);
        pin_mode(GPIOD, p, PIN_OUT_OD);
    }
    // LED off
    pin_write(GPIOC, 0, true);
    pin_mode(GPIOC, 0, PIN_OUT_PP);
    jack_drive(0);
    // Touch pads start driven low
    for (unsigned p = 1; p <= 2; p++) {
        pin_write(GPIOA, p, false);
        pin_mode(GPIOA, p, PIN_OUT_PP);
    }
}

static void i2c_init(void) {
    RCC_APB1PCENR |= RCC_APB1_I2C1;
    RCC_APB1PRSTR |= RCC_APB1_I2C1;
    RCC_APB1PRSTR &= ~RCC_APB1_I2C1;
    pin_mode(GPIOC, 1, PIN_AF_OD);          // SDA
    pin_mode(GPIOC, 2, PIN_AF_OD);          // SCL
    I2C_CTLR1 = I2C_CTLR1_SWRST;
    I2C_CTLR1 = 0;
    I2C_CTLR2 = 24 | I2C_CTLR2_ITEVTEN | I2C_CTLR2_ITBUFEN | I2C_CTLR2_ITERREN;
    I2C_OADDR1 = I2C_ADDR << 1;
    I2C_OADDR2 = 0;
    I2C_CTLR1 = I2C_CTLR1_PE;
    I2C_CTLR1 = I2C_CTLR1_PE | I2C_CTLR1_ACK;
    PFIC_IPRIOR(IRQ_I2C1_EV) = 0x00;        // highest
    PFIC_IPRIOR(IRQ_I2C1_ER) = 0x00;
    irq_enable(IRQ_I2C1_EV);
    irq_enable(IRQ_I2C1_ER);
}

static void watchdog_init(void) {
    // The watchdog runs from the LSI, and its prescaler and reload only take
    // (and their busy flags only clear) once the LSI is running.
    RCC_RSTSCKR |= RCC_LSION;
    while (!(RCC_RSTSCKR & RCC_LSIRDY)) {}
    IWDG_CTLR = 0x5555;
    IWDG_PSCR = 3;        // LSI 128 kHz / 32
    IWDG_RLDR = 1000;     // 250 ms
    while (IWDG_STATR & 3u) {}
    IWDG_CTLR = 0xAAAA;
    IWDG_CTLR = 0xCCCC;
}

// ------------------------------------------------------------------ jack scanning
// The scan runs as a little state machine on the 100 us tick: pick which pin
// is driven low, wait for the lines to settle, read. Every 10 ms one slot
// checks the jack's switches for plug detect instead.
enum { PH_A, PH_B, PH_PLUG };
static unsigned scan_phase = PH_A;
static uint32_t phase_tick, last_plug_ms;
static closures_t scan_c;

static unsigned common_pin(void) {
    return cfg.common == COMMON_T ? J_T : cfg.common == COMMON_R ? J_R : J_S;
}

static void phase_begin(unsigned ph) {
    scan_phase = ph;
    phase_tick = ticks;
    if (ph == PH_PLUG) jack_drive(1u << J_SW);
    else if (ph == PH_B) jack_drive(1u << J_T);
    else jack_drive(1u << common_pin());
}

static void jack_poll(void) {
    if (ticks - phase_tick < SETTLE_TICKS) return;
    uint32_t ms = now_ms();
    switch (scan_phase) {
    case PH_PLUG: {
        // With no plug, the tip and ring springs rest on their switches.
        bool plug = !jack_low(J_T) && !jack_low(J_R);
        jack_plug_sample(&jack, plug, ms);
        last_plug_ms = ms;
        phase_begin(PH_A);
        return;
    }
    case PH_A:
        if (cfg.common == COMMON_AUTO || cfg.common == COMMON_S) {
            scan_c.ts = jack_low(J_T);
            scan_c.rs = jack_low(J_R);
            scan_c.tr = false;
        } else if (cfg.common == COMMON_T) {
            scan_c = (closures_t){jack_low(J_S), false, jack_low(J_R)};
        } else {
            scan_c = (closures_t){false, jack_low(J_S), jack_low(J_T)};
        }
        if (cfg.common == COMMON_AUTO) {
            phase_begin(PH_B);
            return;
        }
        break;
    case PH_B:
        scan_c.tr = jack_low(J_R);
        break;
    }
    jack_scan(&jack, scan_c, ms);
    phase_begin(ms - last_plug_ms >= 10 ? PH_PLUG : PH_A);
}

// ------------------------------------------------------------------ touch
// A pad that isn't plugged in has almost no capacitance, so its reading sits
// near full scale.
#define TOUCH_MISSING (TOUCHADC_FULL / 100u * 97u)

static void touch_poll(uint32_t ms) {
    static uint32_t last_tick;
    if (ticks - last_tick < TOUCH_TICKS) return;
    last_tick = ticks;
    uint16_t f = touchadc_read(GPIOA, 2, 0, TOUCHADC_ITER);
    uint16_t b = touchadc_read(GPIOA, 1, 1, TOUCHADC_ITER);
    touch_update(&touch_front, f, f >= TOUCH_MISSING, ms, cfg.thr_on, cfg.thr_off);
    touch_update(&touch_back, b, b >= TOUCH_MISSING, ms, cfg.thr_on, cfg.thr_off);
}

// ------------------------------------------------------------------ main
int main(void) {
    clock_init();
    gpio_init();
    cfg_load();
    jack_init(&jack, cfg.common, cfg.flags & FLAG_JACK_SWAP);
    touch_init(&touch_front);
    touch_init(&touch_back);
    touchadc_init();
    i2c_init();
    watchdog_init();
    phase_begin(PH_PLUG);

    uint32_t last_active = 0;
    for (;;) {
        IWDG_CTLR = 0xAAAA;
        uint32_t ms = now_ms();

        if (jack.common != cfg.common || jack.swap != !!(cfg.flags & FLAG_JACK_SWAP))
            jack_init(&jack, cfg.common, cfg.flags & FLAG_JACK_SWAP);   // re-learns the plug
        jack_poll();
        touch_poll(ms);

        bool tf = (cfg.flags & FLAG_TOUCH_ON) && touch_front.touched;
        bool tb = (cfg.flags & FLAG_TOUCH_ON) && touch_back.touched;
        if (cfg.flags & FLAG_TOUCH_SWAP) {
            bool t = tf;
            tf = tb;
            tb = t;
        }
        bool jon = cfg.flags & FLAG_JACK_ON;
        out_dit = tf || (jon && jack.dit);
        out_dah = tb || (jon && jack.dah);
        pin_write(GPIOD, 4, !out_dit);
        pin_write(GPIOD, 5, !out_dah);
        pin_write(GPIOD, 6, !(jack.plugged && jon));
        bool led = (cfg.flags & FLAG_LED_ON) && (out_dit || out_dah || (jack.plugged && (ms % 2000u) < 40u));
        pin_write(GPIOC, 0, !led);

        if (out_dit || out_dah) last_active = ms;
        // Erasing and programming flash stalls the CPU for about 6 ms (code
        // runs from flash), so I2C and keying pause. Save only once nothing
        // has been keyed for 300 ms; the host polls 0x1F until it reads 0.
        if (save_req != save_done && (uint32_t)(ms - last_active) >= 300u) save_done = cfg_save();

        irq_off();                          // take the command and clear it in one step
        uint8_t cmd = cmd_pending;
        cmd_pending = 0;
        irq_on();
        if (cmd) {
            if (cmd == 0x5A) cfg = cfg_default;
            else if (cmd == 0xC1) {
                touch_recalibrate(&touch_front);
                touch_recalibrate(&touch_back);
            }
        }
    }
}
