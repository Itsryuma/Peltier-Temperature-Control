#ifndef REGS_H
#define REGS_H

#include <stdint.h>

/* Register addresses from RM0440 (memory map + register chapters) and PM0214 (core). */
#define REG32(addr) (*(volatile uint32_t *)(addr))

/* RCC */
#define RCC_AHB2ENR   REG32(0x4002104CUL)
#define RCC_APB1ENR1  REG32(0x40021058UL)
#define RCC_APB1ENR2  REG32(0x4002105CUL)

/* GPIOA */
#define GPIOA_MODER   REG32(0x48000000UL)
#define GPIOA_OTYPER  REG32(0x48000004UL)
#define GPIOA_IDR     REG32(0x48000010UL)
#define GPIOA_ODR     REG32(0x48000014UL)
#define GPIOA_AFRL    REG32(0x48000020UL)

/* LPUART1 (connected to the ST-LINK virtual COM port on PA2/PA3) */
#define LPUART1_CR1   REG32(0x40008000UL)
#define LPUART1_BRR   REG32(0x4000800CUL)
#define LPUART1_ISR   REG32(0x4000801CUL)
#define LPUART1_TDR   REG32(0x40008028UL)

/* TIM6 basic timer (APB1) */
#define TIM6_CR1      REG32(0x40001000UL)
#define TIM6_EGR      REG32(0x40001014UL)
#define TIM6_CNT      REG32(0x40001024UL)
#define TIM6_PSC      REG32(0x40001028UL)
#define TIM6_ARR      REG32(0x4000102CUL)

/* SysTick */
#define SYST_CSR      REG32(0xE000E010UL)
#define SYST_RVR      REG32(0xE000E014UL)
#define SYST_CVR      REG32(0xE000E018UL)

/* DWT cycle counter (used only to measure timing accuracy) */
#define DEMCR         REG32(0xE000EDFCUL)
#define DWT_CTRL      REG32(0xE0001000UL)
#define DWT_CYCCNT    REG32(0xE0001004UL)

#endif
