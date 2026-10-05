#ifndef TIMING_H
#define TIMING_H

#include <stdint.h>

void timing_init(void);
void delay_us(uint32_t us);
void delay_ms(uint32_t ms);
uint32_t cycles_now(void);

#endif
