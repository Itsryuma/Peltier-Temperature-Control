#include "onewire.h"
#include "regs.h"
#include "timing.h"

/* Bit-banged 1-Wire on PA10 (Nucleo header D2). The pin is open-drain:
 * ODR = 0 pulls the line low, ODR = 1 releases it and the external 4.7 k pull-up
 * takes it high. Timings are the standard-speed values from the DS18B20 datasheet. */
#define OW_PIN 10u

static inline void ow_low(void)     { GPIOA_ODR &= ~(1u << OW_PIN); }
static inline void ow_release(void) { GPIOA_ODR |= (1u << OW_PIN); }
static inline uint32_t ow_sample(void) { return (GPIOA_IDR >> OW_PIN) & 1u; }

void ow_init(void)
{
    ow_release();
    GPIOA_OTYPER |= (1u << OW_PIN);
    GPIOA_MODER = (GPIOA_MODER & ~(3u << (OW_PIN * 2))) | (1u << (OW_PIN * 2));
}

int ow_reset(void)
{
    /* The idle bus must read high (pull-up present). If it reads low it is shorted or
     * unpulled, and a "presence" reading would be meaningless. */
    ow_release();
    delay_us(10);
    if (!ow_sample()) {
        return 0;
    }

    ow_low();
    delay_us(480);
    ow_release();
    delay_us(70);
    int present = !ow_sample(); /* device pulls the line low if present */
    delay_us(410);
    return present;
}

static void ow_write_bit(uint32_t bit)
{
    ow_low();
    if (bit) {
        delay_us(6);
        ow_release();
        delay_us(64);
    } else {
        delay_us(60);
        ow_release();
        delay_us(10);
    }
}

static uint32_t ow_read_bit(void)
{
    ow_low();
    delay_us(6);
    ow_release();
    delay_us(9);
    uint32_t bit = ow_sample();
    delay_us(55);
    return bit;
}

void ow_write_byte(uint8_t b)
{
    for (int i = 0; i < 8; i++) { /* least significant bit first */
        ow_write_bit(b & 1u);
        b >>= 1;
    }
}

uint8_t ow_read_byte(void)
{
    uint8_t b = 0;
    for (int i = 0; i < 8; i++) {
        b |= (uint8_t)(ow_read_bit() << i);
    }
    return b;
}

/* Dallas/Maxim CRC-8, polynomial x^8 + x^5 + x^4 + 1 (0x8C reflected) */
uint8_t ow_crc8(const uint8_t *data, uint32_t len)
{
    uint8_t crc = 0;
    while (len--) {
        uint8_t in = *data++;
        for (int i = 0; i < 8; i++) {
            uint8_t mix = (crc ^ in) & 1u;
            crc >>= 1;
            if (mix) {
                crc ^= 0x8Cu;
            }
            in >>= 1;
        }
    }
    return crc;
}
