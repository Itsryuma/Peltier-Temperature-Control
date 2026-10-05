#include "uart.h"
#include "regs.h"

#define CORE_HZ 16000000u /* HSI16 after reset, PCLK1 = 16 MHz */
#define BAUD    115200u

void uart_init(void)
{
    RCC_AHB2ENR |= (1u << 0); /* GPIOA clock */
    RCC_APB1ENR2 |= (1u << 0); /* LPUART1 clock */
    (void)RCC_APB1ENR2;

    /* PA2 = LPUART1_TX, PA3 = LPUART1_RX: alternate function 12 */
    GPIOA_MODER = (GPIOA_MODER & ~((3u << 4) | (3u << 6))) | (2u << 4) | (2u << 6);
    GPIOA_AFRL = (GPIOA_AFRL & ~((0xFu << 8) | (0xFu << 12))) | (12u << 8) | (12u << 12);

    /* LPUART baud = 256 * fck / BRR */
    LPUART1_BRR = (uint32_t)(((uint64_t)256u * CORE_HZ + BAUD / 2u) / BAUD);
    LPUART1_CR1 = (1u << 3) | (1u << 0); /* TE, UE (8N1 is the default) */
}

void uart_putc(char c)
{
    while (!(LPUART1_ISR & (1u << 7))) { /* TXE */
    }
    LPUART1_TDR = (uint32_t)c;
}

void uart_puts(const char *s)
{
    while (*s) {
        uart_putc(*s++);
    }
}

void uart_put_u32(uint32_t v)
{
    char buf[10];
    int n = 0;
    do {
        buf[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v);
    while (n) {
        uart_putc(buf[--n]);
    }
}

void uart_put_hex8(uint8_t v)
{
    static const char hex[] = "0123456789ABCDEF";
    uart_putc(hex[v >> 4]);
    uart_putc(hex[v & 0xFu]);
}
