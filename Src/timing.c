#include "timing.h"
#include "regs.h"

/* TIM6 free-runs at 1 MHz: 16 MHz / (15 + 1). CNT wraps at 65535, so delays use
 * (now - start) & 0xFFFF, which stays correct across a wrap. Max single delay ~65 ms. */
void timing_init(void)
{
    RCC_APB1ENR1 |= (1u << 4); /* TIM6EN */
    (void)RCC_APB1ENR1;

    TIM6_PSC = 15u;
    TIM6_ARR = 0xFFFFu;
    TIM6_EGR = 1u;  /* UG: load the prescaler */
    TIM6_CR1 = 1u;  /* CEN */

    DEMCR |= (1u << 24);   /* TRCENA */
    DWT_CTRL |= 1u;        /* CYCCNTENA */
}

void delay_us(uint32_t us)
{
    uint32_t start = TIM6_CNT;
    while (((TIM6_CNT - start) & 0xFFFFu) < us) {
    }
}

void delay_ms(uint32_t ms)
{
    while (ms--) {
        delay_us(1000);
    }
}

uint32_t cycles_now(void)
{
    return DWT_CYCCNT;
}
