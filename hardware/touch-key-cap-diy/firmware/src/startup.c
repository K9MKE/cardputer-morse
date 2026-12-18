// Reset and interrupt vectors for the CH32V003 (QingKe V2A core).
// The table is in vectored mode: entry 0 is a jump to the reset code, the
// rest are handler addresses. Unused entries go to a loop the watchdog ends.
#include <stdint.h>

extern int main(void);
extern uint32_t _data_lma[], _data_vma[], _edata[], _sbss[], _ebss[];

void SysTick_Handler(void) __attribute__((weak, alias("default_handler")));
void I2C1_EV_IRQHandler(void) __attribute__((weak, alias("default_handler")));
void I2C1_ER_IRQHandler(void) __attribute__((weak, alias("default_handler")));

void __attribute__((interrupt, used)) default_handler(void) {
    for (;;) {}
}

void __attribute__((naked, section(".init"), used)) _start(void) {
    __asm volatile (
        ".option push\n"
        ".option norvc\n"
        "j reset_handler\n"
        ".word 0\n"                       // 1
        ".word default_handler\n"         // 2 NMI
        ".word default_handler\n"         // 3 hard fault
        ".word 0, 0, 0, 0, 0, 0, 0, 0\n"  // 4-11
        ".word SysTick_Handler\n"         // 12
        ".word 0\n"                       // 13
        ".word default_handler\n"         // 14 software
        ".word 0\n"                       // 15
        ".word default_handler, default_handler, default_handler, default_handler\n"  // 16-19
        ".word default_handler, default_handler\n"                                    // 20-21
        ".word default_handler, default_handler, default_handler, default_handler\n"  // 22-25 DMA
        ".word default_handler, default_handler, default_handler\n"                   // 26-28 DMA
        ".word default_handler\n"         // 29 ADC
        ".word I2C1_EV_IRQHandler\n"      // 30
        ".word I2C1_ER_IRQHandler\n"      // 31
        ".word default_handler, default_handler, default_handler, default_handler\n"  // 32-35
        ".word default_handler, default_handler, default_handler\n"                   // 36-38
        ".option pop\n");
}

void __attribute__((naked, used)) reset_handler(void) {
    __asm volatile (
        ".option push\n"
        ".option norelax\n"
        "la gp, __global_pointer$\n"
        ".option pop\n"
        "la sp, _eusrstack\n"
        "li a0, 0x1880\n"          // MPP = machine mode, MPIE: interrupts on after mret
        "csrw mstatus, a0\n"
        "la a0, _start\n"
        "ori a0, a0, 3\n"          // vectored, absolute addresses
        "csrw mtvec, a0\n"
        "j c_reset\n");
}

void __attribute__((used, noreturn)) c_reset(void) {
    uint32_t *src = _data_lma, *dst = _data_vma;
    while (dst < _edata) *dst++ = *src++;
    for (dst = _sbss; dst < _ebss;) *dst++ = 0;
    __asm volatile ("csrw mepc, %0\n mret" :: "r"(main));
    __builtin_unreachable();
}

// The compiler may call these for struct copies and clears.
void *memset(void *d, int c, unsigned n) {
    unsigned char *p = d;
    while (n--) *p++ = (unsigned char)c;
    return d;
}
void *memcpy(void *d, const void *s, unsigned n) {
    unsigned char *p = d;
    const unsigned char *q = s;
    while (n--) *p++ = *q++;
    return d;
}
