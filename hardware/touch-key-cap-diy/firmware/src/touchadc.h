// ADC-based capacitive touch for the CH32V003. A touch lowers the reading.
#pragma once
#include <stdint.h>

#include "ch32v003.h"

#define TOUCHADC_ITER 8u
#define TOUCHADC_FULL (TOUCHADC_ITER * 3u * 1023u)   // reading with no load at all

void touchadc_init(void);
// Sum of 3 x iterations 10-bit readings of one pad (pin of port g, ADC channel ch).
// Leaves the pin driven low.
uint16_t touchadc_read(gpio_t *g, unsigned pin, unsigned ch, unsigned iterations);
