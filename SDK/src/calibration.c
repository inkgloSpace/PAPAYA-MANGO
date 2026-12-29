#include "calibration_state.h"
#include "spi1_private.h"
static cal_data_t data;
static papaya_calibration_info_t info;
static bool loaded;
papaya_status_t papaya_calibration_load(void)
{
    if(loaded)return PAPAYA_OK;
    papaya_status_t r=spi1_cal_begin();
    if(r!=PAPAYA_OK)return r;
    r=cal_read(spi1_cal_read,0,&data);
    spi1_cal_end();
    if(r!=PAPAYA_OK)return r;
    cal_validate(&data,&info);
    loaded=true;
    return PAPAYA_OK;
}
papaya_status_t papaya_calibration_info(papaya_calibration_info_t *out)
{
    if(!out)return PAPAYA_INVALID_ARGUMENT;
    if(!loaded)return PAPAYA_NOT_INITIALIZED;
    *out=info;return PAPAYA_OK;
}
papaya_status_t calibration_output_code(uint8_t ch,int32_t mv,uint16_t *code)
{
    if(!loaded)return PAPAYA_NOT_INITIALIZED;
    return cal_output_code(&data,&info,ch,mv,code);
}
papaya_status_t papaya_calibration_input_mv(uint8_t ch,uint16_t raw,int32_t *mv)
{
    if(!loaded)return PAPAYA_NOT_INITIALIZED;
    return cal_input_mv(&data,&info,ch,raw,mv);
}
papaya_status_t calibration_prepare_curve(uint8_t ch,papaya_dac_range_t range,papaya_dac_curve_t *curve)
{
    if(!loaded)return PAPAYA_NOT_INITIALIZED;
    return cal_prepare_curve(&data,&info,ch,range,curve);
}
