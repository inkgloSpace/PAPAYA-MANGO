#ifndef PAPAYA_SPI1_PRIVATE_H
#define PAPAYA_SPI1_PRIVATE_H
#include "papaya/platform.h"
#include <stddef.h>
papaya_status_t spi1_cal_begin(void);
bool spi1_cal_read(void *ctx,uint32_t address,uint8_t *data,size_t n);
void spi1_cal_end(void);
papaya_status_t spi1_dac_begin(void);
bool spi1_dac_frame(const uint16_t codes[8]);
bool spi1_dac_frame_rt(const uint16_t codes[8],uint32_t deadline);
#endif
