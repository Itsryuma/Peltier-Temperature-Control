#ifndef ONEWIRE_H
#define ONEWIRE_H

#include <stdint.h>

void ow_init(void);
int ow_reset(void); /* returns 1 if a device answered with a presence pulse */
void ow_write_byte(uint8_t b);
uint8_t ow_read_byte(void);
uint8_t ow_crc8(const uint8_t *data, uint32_t len);

#endif
