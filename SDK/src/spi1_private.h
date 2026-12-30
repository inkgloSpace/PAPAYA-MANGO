#ifndef PAPAYA_SPI1_PRIVATE_H
#define PAPAYA_SPI1_PRIVATE_H
#include "papaya/platform.h"
#include <stddef.h>
papaya_status_t spi1_cal_begin(void);
bool spi1_cal_read(void *ctx,uint32_t address,uint8_t *data,size_t n);
void spi1_cal_end(void);
papaya_status_t spi1_dac_begin(void);
void spi1_dac_end(void);
papaya_status_t spi1_store_begin(void);
void spi1_store_end(void);
bool spi1_store_read(void *,uint32_t,void *,size_t);
bool spi1_store_program(void *,uint32_t,const void *,size_t);
bool spi1_store_erase(void *,uint32_t);
bool spi1_dac_frame(const uint16_t codes[8]);
bool spi1_dac_frame_rt(const uint16_t codes[8],uint32_t deadline);
#endif
