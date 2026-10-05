#include <stdint.h>
#include "regs.h"
#include "uart.h"
#include "timing.h"
#include "onewire.h"

#define LD2_PIN 5u /* Nucleo-G491RE LD2 = PA5 */

#define OW_CMD_READ_ROM     0x33u
#define OW_CMD_SKIP_ROM     0xCCu
#define OW_CMD_CONVERT_T    0x44u
#define OW_CMD_READ_SCRATCH 0xBEu

static void print_temp_x10000(int32_t t)
{
    if (t < 0) {
        uart_putc('-');
        t = -t;
    }
    uart_put_u32((uint32_t)t / 10000u);
    uart_putc('.');
    uint32_t frac = (uint32_t)t % 10000u;
    for (uint32_t d = 1000u; d > 0u; d /= 10u) {
        uart_putc((char)('0' + (frac / d) % 10u));
    }
}

/* 3b: check delay_us() against the CPU cycle counter. 1000 x 1 ms must be 16,000,000 cycles. */
static void timing_selftest(void)
{
    uint32_t t0 = cycles_now();
    for (int i = 0; i < 1000; i++) {
        delay_us(1000);
    }
    uint32_t cycles = cycles_now() - t0;
    uart_puts("timing: 1000 x delay_us(1000) = ");
    uart_put_u32(cycles);
    uart_puts(" cycles (ideal 16000000)\r\n");
}

/* 3d: read the 64-bit ROM code and check its CRC */
static int read_rom(void)
{
    uint8_t rom[8];
    if (!ow_reset()) {
        return 0;
    }
    ow_write_byte(OW_CMD_READ_ROM);
    for (int i = 0; i < 8; i++) {
        rom[i] = ow_read_byte();
    }
    uart_puts("ROM: ");
    for (int i = 7; i >= 0; i--) {
        uart_put_hex8(rom[i]);
    }
    if (ow_crc8(rom, 8) != 0 || rom[0] != 0x28u) { /* an all-zero ROM would pass the CRC alone */
        uart_puts(" - CRC or family code wrong, ignoring\r\n");
        return 0;
    }
    uart_puts(" CRC ok, family 0x28 = DS18B20\r\n");
    return 1;
}

int main(void)
{
    RCC_AHB2ENR |= (1u << 0); /* GPIOA clock */
    (void)RCC_AHB2ENR;
    GPIOA_MODER = (GPIOA_MODER & ~(3u << (LD2_PIN * 2))) | (1u << (LD2_PIN * 2));

    uart_init();
    timing_init();
    ow_init();

    uart_puts("\r\n--- Peltier controller: Stage 3 (DS18B20) ---\r\n");
    timing_selftest();

    for (;;) {
        if (read_rom()) {
            break;
        }
        uart_puts("no DS18B20 found (no presence pulse) - check wiring and 4.7k pull-up\r\n");
        GPIOA_ODR ^= (1u << LD2_PIN);
        delay_ms(1000);
    }

    uint32_t ok = 0, bad = 0;
    for (;;) {
        uint8_t sp[9];

        if (!ow_reset()) {
            bad++;
            uart_puts("no presence\r\n");
            delay_ms(1000);
            continue;
        }
        ow_write_byte(OW_CMD_SKIP_ROM);
        ow_write_byte(OW_CMD_CONVERT_T);
        delay_ms(750); /* 12-bit conversion time */

        ow_reset();
        ow_write_byte(OW_CMD_SKIP_ROM);
        ow_write_byte(OW_CMD_READ_SCRATCH);
        for (int i = 0; i < 9; i++) {
            sp[i] = ow_read_byte();
        }

        if (ow_crc8(sp, 9) == 0) {
            ok++;
            int16_t raw = (int16_t)((uint16_t)sp[1] << 8 | sp[0]);
            uart_puts("T = ");
            print_temp_x10000((int32_t)raw * 625);
            uart_puts(" C   (ok ");
            uart_put_u32(ok);
            uart_puts(", crc errors ");
            uart_put_u32(bad);
            uart_puts(")\r\n");
            GPIOA_ODR ^= (1u << LD2_PIN);
        } else {
            bad++;
            uart_puts("CRC error, scratchpad: ");
            for (int i = 0; i < 9; i++) {
                uart_put_hex8(sp[i]);
                uart_putc(' ');
            }
            uart_puts("\r\n");
        }
        delay_ms(250);
    }
}
