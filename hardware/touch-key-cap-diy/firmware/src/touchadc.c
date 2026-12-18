// ADC touch sensing on the CH32V003, after the method in cnlohr's ch32fun
// (MIT licence): hold the pad low, start an ADC conversion, then let the
// pin's internal pull-up charge the pad. The ADC samples part-way up the
// curve, so more capacitance (a finger) gives a lower reading. Each call
// sums 3 x iterations readings, taken at three slightly different delays to
// smooth over the ADC's step errors.
#include "touchadc.h"

#include "ch32v003.h"

#define SAMPLE_TIME 2u   // 15 ADC cycles (0.6 us at 24 MHz)

void touchadc_init(void) {
    RCC_CFGR0 &= ~RCC_ADCPRE_MASK;          // ADC clock = 48 MHz / 2
    RCC_APB2PCENR |= RCC_APB2_ADC1;
    RCC_APB2PRSTR |= RCC_APB2_ADC1;
    RCC_APB2PRSTR &= ~RCC_APB2_ADC1;
    ADC_RSQR1 = 0;
    ADC_RSQR2 = 0;
    ADC_CTLR2 |= ADC_ADON | ADC_EXTSEL_SW;
    ADC_CTLR2 |= ADC_RSTCAL;
    while (ADC_CTLR2 & ADC_RSTCAL) {}
    ADC_CTLR2 |= ADC_CAL;
    while (ADC_CTLR2 & ADC_CAL) {}
}

#define NOPS(n) __asm volatile (".rept " #n "\n nop\n .endr")

// One reading: start the conversion, wait `extra` cycles, release the pin.
#define ONE(extra)                                              \
    do {                                                        \
        irq_off();                                              \
        ADC_CTLR2 = ADC_SWSTART | ADC_ADON | ADC_EXTSEL_SW;     \
        NOPS(extra);                                            \
        g->CFGLR = cfg_in;        /* input, pull-down (OUTDR 0) */ \
        g->BSHR = bit;            /* pull-up: the pad charges */ \
        irq_on();                                               \
        while (!(ADC_STATR & ADC_EOC)) {}                       \
        g->BCR = bit;             /* pull-down, then drive low */ \
        g->CFGLR = cfg_low;                                     \
        sum += ADC_RDATAR & 0x3FFu;                             \
    } while (0)

// Runs from RAM: flash wait states would add timing jitter.
__attribute__((section(".ramfunc"), noinline))
uint16_t touchadc_read(gpio_t *g, unsigned pin, unsigned ch, unsigned iterations) {
    const uint32_t shift = 4u * pin, bit = 1u << pin;
    const uint32_t base = g->CFGLR & ~(0xFu << shift);
    const uint32_t cfg_in = base | ((uint32_t)PIN_IN_PULL << shift);
    const uint32_t cfg_low = base | ((uint32_t)PIN_OUT_PP << shift);
    ADC_RSQR3 = ch;
    ADC_SAMPTR2 = (ADC_SAMPTR2 & ~(7u << (3u * ch))) | (SAMPLE_TIME << (3u * ch));
    g->BCR = bit;
    g->CFGLR = cfg_low;
    uint32_t sum = 0;
    for (unsigned i = 0; i < iterations; i++) {
        ONE(0);
        ONE(2);
        ONE(4);
    }
    return (uint16_t)sum;
}
