#ifndef PAPAYA_CALIBRATION_STATE_H
#define PAPAYA_CALIBRATION_STATE_H
#include "papaya/dac.h"
#include <stddef.h>
typedef struct {
    uint16_t output[8][4],input[4][2];
    uint32_t input_q8[4][4],input_mask;
    int8_t delta[8][181];
    uint32_t nonlinear_mask,generation;
    uint16_t version;
} cal_data_t;
typedef bool (*cal_read_fn)(void *ctx,uint32_t addr,uint8_t *dst,size_t n);
papaya_status_t cal_read(cal_read_fn read,void *ctx,cal_data_t *d);
papaya_status_t cal_decode(const uint8_t *data,size_t n,cal_data_t *d);
void cal_validate(const cal_data_t *d,papaya_calibration_info_t *info);
papaya_status_t cal_output_code(const cal_data_t *d,const papaya_calibration_info_t *info,uint8_t ch,int32_t mv,uint16_t *code);
papaya_status_t cal_input_mv(const cal_data_t *d,const papaya_calibration_info_t *info,uint8_t ch,uint16_t raw,int32_t *mv);
papaya_status_t calibration_output_code(uint8_t ch,int32_t mv,uint16_t *code);
papaya_status_t cal_prepare_curve(const cal_data_t *d,const papaya_calibration_info_t *info,uint8_t ch,papaya_dac_range_t range,papaya_dac_curve_t *curve);
papaya_status_t calibration_prepare_curve(uint8_t ch,papaya_dac_range_t range,papaya_dac_curve_t *curve);
#endif
