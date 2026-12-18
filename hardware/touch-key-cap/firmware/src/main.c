// Touch key cap firmware (STM32F042K6).
//
// Reads the key jack and the two touch pads and drives three open-drain
// lines to the CardputerZero's header, so the app sees a plain paddle:
//   PA0 -> G26 dit, PA1 -> G23 dah (low = pressed), PA2 -> G22 (low = key plugged in).
// Settings and status over I2C at 0x5B (see the register map below and README).
//
// Jack: tip PB5, ring PB4, sleeve PB3, tip switch PA15, ring switch PF0.
// Touch: TSC group 4 (PA12 front pad, PA11 sampling cap) and group 2
// (PA7 back pad, PA6 sampling cap). LED PB1 (low = on). I2C1 PB6/PB7.
#include <stdbool.h>
#include <stdint.h>

#include "keylogic.h"
#include "regs.h"
#include "touch.h"

#define FW_VERSION 1
#define I2C_ADDR 0x5B
#define TICK_HZ 10000u          // SysTick rate: 100 us
#define SETTLE_TICKS 2          // after changing which jack pin is driven

// ------------------------------------------------------------------ settings
#define CFG_ADDR 0x08007C00u    // last 1 KB page
#define CFG_MAGIC 0x4B43u       // "KC"
enum { FLAG_JACK_SWAP = 1, FLAG_TOUCH_SWAP = 2, FLAG_TOUCH_ON = 4, FLAG_JACK_ON = 8, FLAG_LED_ON = 16 };
typedef struct {
    uint16_t magic;
    uint8_t common, flags, thr_on, thr_off, reserved[2];
    uint16_t check;
    uint16_t pad;
} cfg_t;
static cfg_t cfg;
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

static void flash_wait(void) { while (FLASH_SR & FLASH_SR_BSY) {} }

static void cfg_save(void) {
    // Snapshot the settings with interrupts off for a moment, so an I2C write
    // can't change them between the checksum and the programming. Erase and
    // program run with interrupts on: the I2C slave doesn't stretch the clock.
    static cfg_t snap;
    __asm volatile ("cpsid i" ::: "memory");
    snap = cfg;
    __asm volatile ("cpsie i" ::: "memory");
    snap.magic = CFG_MAGIC;
    snap.check = cfg_sum(&snap);
    FLASH_KEYR = 0x45670123u;
    FLASH_KEYR = 0xCDEF89ABu;
    flash_wait();
    FLASH_CR = FLASH_CR_PER;
    FLASH_AR = CFG_ADDR;
    FLASH_CR = FLASH_CR_PER | FLASH_CR_STRT;
    flash_wait();
    FLASH_SR = FLASH_SR_EOP;
    FLASH_CR = FLASH_CR_PG;
    const uint16_t *src = (const uint16_t *)&snap;
    volatile uint16_t *dst = (volatile uint16_t *)CFG_ADDR;
    for (unsigned i = 0; i < sizeof cfg / 2; i++) {
        dst[i] = src[i];
        flash_wait();
    }
    FLASH_SR = FLASH_SR_EOP;
    FLASH_CR = FLASH_CR_LOCK;
}

// ------------------------------------------------------------------ time
// Both counters wrap; every comparison is a subtraction, so wrapping is harmless.
static volatile uint32_t ticks, ms_count;
void SysTick_Handler(void) {
    static uint8_t sub;
    ticks++;
    if (++sub >= TICK_HZ / 1000u) {
        sub = 0;
        ms_count++;
    }
}
static uint32_t now_ms(void) { return ms_count; }

// ------------------------------------------------------------------ GPIO helpers
static void pin_mode(gpio_t *g, unsigned pin, unsigned mode) {   // 0 in, 1 out, 2 AF, 3 analog
    g->MODER = (g->MODER & ~(3u << (2 * pin))) | (mode << (2 * pin));
}
static void pin_pull(gpio_t *g, unsigned pin, unsigned pull) {   // 0 none, 1 up, 2 down
    g->PUPDR = (g->PUPDR & ~(3u << (2 * pin))) | (pull << (2 * pin));
}
static void pin_af(gpio_t *g, unsigned pin, unsigned af) {
    g->AFR[pin >> 3] = (g->AFR[pin >> 3] & ~(15u << (4 * (pin & 7)))) | (af << (4 * (pin & 7)));
    pin_mode(g, pin, 2);
}
static void pin_od(gpio_t *g, unsigned pin, bool od) {
    if (od) g->OTYPER |= 1u << pin;
    else g->OTYPER &= ~(1u << pin);
}
static bool pin_read(gpio_t *g, unsigned pin) { return (g->IDR >> pin) & 1u; }
static void pin_write(gpio_t *g, unsigned pin, bool high) { g->BSRR = high ? (1u << pin) : (1u << (pin + 16)); }

// Jack pins
typedef struct { gpio_t *g; uint8_t pin; } io_t;
enum { J_T, J_R, J_S, J_TN, J_RN, J_COUNT };
static const io_t jack_io[J_COUNT] = {
    [J_T] = {GPIOB, 5}, [J_R] = {GPIOB, 4}, [J_S] = {GPIOB, 3}, [J_TN] = {GPIOA, 15}, [J_RN] = {GPIOF, 0},
};

// Drive the pins in `low_mask` low; every other jack pin is an input with pull-up.
static void jack_drive(unsigned low_mask) {
    for (unsigned i = 0; i < J_COUNT; i++) {
        const io_t *io = &jack_io[i];
        if (low_mask & (1u << i)) {
            pin_write(io->g, io->pin, false);
            pin_mode(io->g, io->pin, 1);
        } else {
            pin_mode(io->g, io->pin, 0);
            pin_pull(io->g, io->pin, 1);
        }
    }
}
static bool jack_low(unsigned i) { return !pin_read(jack_io[i].g, jack_io[i].pin); }

// ------------------------------------------------------------------ state
static jack_t jack;
static touch_t touch_front, touch_back;
static bool out_dit, out_dah;
static volatile uint8_t cmd_pending;
static volatile bool save_pending;      // 0x1F reads 0xA5 until the save is done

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
    case 0x1F: return save_pending ? 0xA5 : 0;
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
        if (v == 0xA5) save_pending = true;     // busy from the moment it's accepted
        else cmd_pending = v;
        break;
    default: break;
    }
}

static void i2c_preload(void);

// With no clock stretching, the first byte of a read must be in TXDR before
// the address arrives. Reload it from the current value while the bus is idle.
static void i2c_refresh(void) {
    __asm volatile ("cpsid i" ::: "memory");
    if (!(I2C1_ISR & I2C_ISR_BUSY)) i2c_preload();
    __asm volatile ("cpsie i" ::: "memory");
}

static void i2c_preload(void) {
    I2C1_ISR = I2C_ISR_TXE;                 // flush, then load the first byte of a read
    reg_latch_r = 0xFF;                     // a new read never uses an older read's latch
    I2C1_TXDR = reg_read(i2c_ptr);
    i2c_tx_ptr = (uint8_t)(i2c_ptr + 1);
}

void I2C1_IRQHandler(void) {
    uint32_t isr = I2C1_ISR;
    if (isr & I2C_ISR_ADDR) {
        I2C1_ICR = I2C_ISR_ADDR;
        if (!(isr & I2C_ISR_DIR)) i2c_first = true;
    }
    if (isr & I2C_ISR_RXNE) {
        uint8_t b = (uint8_t)I2C1_RXDR;
        if (i2c_first) {
            i2c_first = false;
            i2c_ptr = i2c_wptr = b;
            i2c_preload();
        } else {
            reg_write(i2c_wptr, b);
            i2c_wptr++;
            i2c_preload();                  // a repeated-start read sees the new value
        }
    }
    if (isr & I2C_ISR_TXIS) I2C1_TXDR = reg_read(i2c_tx_ptr++);
    if (isr & I2C_ISR_STOPF) {
        I2C1_ICR = I2C_ISR_STOPF;
        i2c_first = false;
        i2c_preload();
    }
    if (isr & (I2C_ISR_NACKF | I2C_ISR_BERR | I2C_ISR_ARLO | I2C_ISR_OVR))
        I2C1_ICR = isr & (I2C_ISR_NACKF | I2C_ISR_BERR | I2C_ISR_ARLO | I2C_ISR_OVR);
}

// ------------------------------------------------------------------ init
static void clock_init(void) {
    FLASH_ACR = (1u << 4) | 1u;             // prefetch, one wait state for 48 MHz
    RCC_CR2 |= RCC_CR2_HSI48ON;
    while (!(RCC_CR2 & RCC_CR2_HSI48RDY)) {}
    RCC_CFGR = (RCC_CFGR & ~3u) | 3u;       // SYSCLK = HSI48
    while (((RCC_CFGR >> 2) & 3u) != 3u) {}
    SYST_RVR = 48000000u / TICK_HZ - 1;
    SYST_CVR = 0;
    SYST_CSR = 7;                           // core clock, interrupt, enable
}

static void gpio_init(void) {
    RCC_AHBENR |= RCC_AHBENR_IOPA | RCC_AHBENR_IOPB | RCC_AHBENR_IOPF | RCC_AHBENR_TSC;
    // Outputs to the device: open drain, released (high-Z) at start
    for (unsigned p = 0; p <= 2; p++) {
        pin_write(GPIOA, p, true);
        pin_od(GPIOA, p, true);
        pin_mode(GPIOA, p, 1);
    }
    // LED off
    pin_write(GPIOB, 1, true);
    pin_mode(GPIOB, 1, 1);
    jack_drive(0);
}

static void tsc_init(void) {
    pin_af(GPIOA, 6, 3);  pin_od(GPIOA, 6, true);    // G2 sampling cap
    pin_af(GPIOA, 7, 3);  pin_od(GPIOA, 7, false);   // G2 back pad
    pin_af(GPIOA, 11, 3); pin_od(GPIOA, 11, true);   // G4 sampling cap
    pin_af(GPIOA, 12, 3); pin_od(GPIOA, 12, false);  // G4 front pad
    // 2-cycle charge pulses at 48/8 = 6 MHz, max count 16383
    TSC_CR = (1u << 28) | (1u << 24) | (3u << 12) | (6u << 5) | 1u;
    uint32_t used = TSC_BIT(2, 3) | TSC_BIT(2, 4) | TSC_BIT(4, 3) | TSC_BIT(4, 4);
    TSC_IOHCR &= ~used;
    TSC_IOSCR = TSC_BIT(2, 3) | TSC_BIT(4, 3);
    TSC_IOCCR = TSC_BIT(2, 4) | TSC_BIT(4, 4);
    TSC_IOGCSR = (1u << 1) | (1u << 3);   // groups 2 (back) and 4 (front)
}

#define G_BACK  (1u << 1)     // TSC group 2
#define G_FRONT (1u << 3)     // TSC group 4
#define TSC_MAX 16383u

static void tsc_start(void) {
    TSC_ICR = TSC_EOAF | TSC_MCEF;
    TSC_CR |= 2u;
}

static void i2c_init(void) {
    RCC_APB1ENR |= RCC_APB1ENR_I2C1;
    pin_od(GPIOB, 6, true);
    pin_od(GPIOB, 7, true);
    pin_af(GPIOB, 6, 1);
    pin_af(GPIOB, 7, 1);
    I2C1_CR1 = 0;
    I2C1_TIMINGR = 0x00310309u;             // I2C kernel clock HSI 8 MHz; data setup/hold for up to 400 kHz
    I2C1_OAR1 = (1u << 15) | (I2C_ADDR << 1);
    I2C1_CR1 = I2C_CR1_NOSTRETCH | I2C_CR1_ADDRIE | I2C_CR1_RXIE | I2C_CR1_TXIE | I2C_CR1_STOPIE |
               I2C_CR1_ERRIE | I2C_CR1_PE;
    i2c_preload();
    NVIC_ISER = 1u << I2C1_IRQn;
}

static void watchdog_init(void) {
    IWDG_KR = 0xCCCC;
    IWDG_KR = 0x5555;
    IWDG_PR = 2;          // LSI 40 kHz / 16
    IWDG_RLR = 625;       // 250 ms
    while (IWDG_SR) {}
    IWDG_KR = 0xAAAA;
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
    if (ph == PH_PLUG) jack_drive((1u << J_TN) | (1u << J_RN));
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

// ------------------------------------------------------------------ main
int main(void) {
    clock_init();
    gpio_init();
    cfg_load();
    jack_init(&jack, cfg.common, cfg.flags & FLAG_JACK_SWAP);
    touch_init(&touch_front);
    touch_init(&touch_back);
    tsc_init();
    i2c_init();
    watchdog_init();
    phase_begin(PH_PLUG);
    tsc_start();

    uint32_t last_refresh = 0, last_active = 0, last_probe = 0;
    bool front_missing = false, back_missing = false;
    for (;;) {
        IWDG_KR = 0xAAAA;
        uint32_t ms = now_ms();
        if (ms != last_refresh) {
            last_refresh = ms;
            i2c_refresh();
        }

        if (jack.common != cfg.common || jack.swap != !!(cfg.flags & FLAG_JACK_SWAP))
            jack_init(&jack, cfg.common, cfg.flags & FLAG_JACK_SWAP);   // re-learns the plug
        jack_poll();

        // A missing pad runs its group to the max count (about 11 ms). So a
        // group that came back missing is left out of the acquisitions and only
        // probed every 500 ms; the working pad keeps its fast updates.
        uint32_t tisr = TSC_ISR;
        if (tisr & TSC_EOAF) {
            bool err = tisr & TSC_MCEF;
            uint32_t gm = TSC_IOGCSR & 0xFFu;
            if (gm & G_FRONT) {
                bool miss = err && TSC_IOGCR(4) >= TSC_MAX;
                touch_update(&touch_front, (uint16_t)TSC_IOGCR(4), miss, ms, cfg.thr_on, cfg.thr_off);
                front_missing = miss;
            }
            if (gm & G_BACK) {
                bool miss = err && TSC_IOGCR(2) >= TSC_MAX;
                touch_update(&touch_back, (uint16_t)TSC_IOGCR(2), miss, ms, cfg.thr_on, cfg.thr_off);
                back_missing = miss;
            }
            uint32_t next = (front_missing ? 0 : G_FRONT) | (back_missing ? 0 : G_BACK);
            if ((front_missing || back_missing) && (uint32_t)(ms - last_probe) >= 500u) {
                next = G_FRONT | G_BACK;
                last_probe = ms;
            }
            if (next) {
                TSC_IOGCSR = next;
                tsc_start();
            } else {
                TSC_ICR = TSC_EOAF | TSC_MCEF;   // both missing: idle until the next probe
            }
        } else if (!(TSC_CR & 2u) && (uint32_t)(ms - last_probe) >= 500u) {
            last_probe = ms;                // idle with both pads missing: probe
            TSC_IOGCSR = G_FRONT | G_BACK;
            tsc_start();
        }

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
        pin_write(GPIOA, 0, !out_dit);
        pin_write(GPIOA, 1, !out_dah);
        pin_write(GPIOA, 2, !(jack.plugged && jon));
        bool led = (cfg.flags & FLAG_LED_ON) && (out_dit || out_dah || (jack.plugged && (ms % 2000u) < 40u));
        pin_write(GPIOB, 1, !led);

        if (out_dit || out_dah) last_active = ms;
        // Erasing and programming flash stalls the CPU for up to ~40 ms (code
        // runs from flash), so I2C and keying pause. Save only once nothing
        // has been keyed for 300 ms; the host polls 0x1F until it reads 0.
        if (save_pending && (uint32_t)(ms - last_active) >= 300u) {
            cfg_save();
            save_pending = false;
        }

        uint8_t cmd = cmd_pending;
        if (cmd) {
            cmd_pending = 0;
            if (cmd == 0x5A) cfg = cfg_default;
            else if (cmd == 0xC1) {
                touch_recalibrate(&touch_front);
                touch_recalibrate(&touch_back);
            }
        }
    }
}
