#include "papaya/dac.h"
#include "calibration_state.h"
#include "spi1_private.h"
#include "papaya/timer.h"
static papaya_dac_range_t configured[8];
static volatile bool started;
static bool ranges_set;
static bool rt_owned;
static bool range_valid(papaya_dac_range_t r)
{return r==PAPAYA_DAC_0_5V||r==PAPAYA_DAC_0_10V||r==PAPAYA_DAC_BIPOLAR_5V;}
static bool fits(papaya_dac_range_t r,int32_t mv)
{return mv>=(r==PAPAYA_DAC_BIPOLAR_5V?-5000:0)&&mv<=(r==PAPAYA_DAC_0_10V?10000:5000);}
papaya_status_t papaya_dac_init(const papaya_dac_range_t ranges[8])
{
    if(rt_owned)return PAPAYA_BUSY;
    if(!ranges)return PAPAYA_INVALID_ARGUMENT;
    for(unsigned i=0;i<8;++i)if(!range_valid(ranges[i])||(ranges_set&&configured[i]!=ranges[i]))return PAPAYA_INVALID_ARGUMENT;
    if(started)return PAPAYA_OK;
    papaya_calibration_info_t info;
    papaya_status_t r=papaya_calibration_info(&info);
    if(r!=PAPAYA_OK)return r;
    if(info.output_valid_mask!=255u)return PAPAYA_CALIBRATION_UNAVAILABLE;
    uint16_t codes[8];
    for(unsigned i=0;i<8;++i){
        r=calibration_output_code(i,0,&codes[i]);
        if(r!=PAPAYA_OK)return r;
    }
    r=spi1_dac_begin();
    if(r!=PAPAYA_OK)return r;
    for(unsigned i=0;i<8;++i)configured[i]=ranges[i];
    ranges_set=true;
    if(!spi1_dac_frame(codes))return PAPAYA_IO_ERROR;
    started=true;
    return PAPAYA_OK;
}
papaya_status_t papaya_dac_write(const int32_t mv[8])
{
    if(rt_owned)return PAPAYA_BUSY;
    if(!mv)return PAPAYA_INVALID_ARGUMENT;
    if(!started)return PAPAYA_NOT_INITIALIZED;
    uint16_t codes[8];
    for(unsigned i=0;i<8;++i){
        if(!fits(configured[i],mv[i]))return PAPAYA_INVALID_ARGUMENT;
        papaya_status_t r=calibration_output_code(i,mv[i],&codes[i]);
        if(r!=PAPAYA_OK)return r;
    }
    if(!spi1_dac_frame(codes)){started=false;return PAPAYA_IO_ERROR;}
    return PAPAYA_OK;
}
papaya_status_t papaya_dac_zero(void)
{
    static const int32_t zero[8]={0};
    return papaya_dac_write(zero);
}

papaya_status_t papaya_dac_stop(void)
{
    uint32_t ipsr;
    __asm volatile("mrs %0,ipsr":"=r"(ipsr));
    if(ipsr||rt_owned)return PAPAYA_BUSY;
    papaya_timer_stats_t stats;if(papaya_timer_stats(&stats)!=PAPAYA_OK||stats.running)return PAPAYA_BUSY;
    papaya_status_t r=papaya_dac_zero();
    if(r!=PAPAYA_OK)return r;
    started=false;spi1_dac_end();return PAPAYA_OK;
}
papaya_status_t papaya_dac_encode(unsigned channel,int32_t mv,uint16_t *code)
{
    if(!code||channel>=8u)return PAPAYA_INVALID_ARGUMENT;
    if(!started)return PAPAYA_NOT_INITIALIZED;
    if(!fits(configured[channel],mv))return PAPAYA_INVALID_ARGUMENT;
    return calibration_output_code(channel,mv,code);
}
papaya_status_t papaya_dac_encode_frame(const int32_t mv[8],uint16_t codes[8])
{
    if(!mv||!codes)return PAPAYA_INVALID_ARGUMENT;
    uint16_t converted[8];
    for(unsigned i=0;i<8;++i){
        papaya_status_t r=papaya_dac_encode(i,mv[i],&converted[i]);
        if(r!=PAPAYA_OK)return r;
    }
    for(unsigned i=0;i<8;++i)codes[i]=converted[i];
    return PAPAYA_OK;
}
papaya_status_t papaya_dac_prepare_curve(unsigned ch,papaya_dac_curve_t *curve)
{
    if(!curve||ch>=8)return PAPAYA_INVALID_ARGUMENT;
    if(!started)return PAPAYA_NOT_INITIALIZED;
    return calibration_prepare_curve((uint8_t)ch,configured[ch],curve);
}
static bool valid_codes(const uint16_t codes[8])
{
    if(!codes)return false;
    for(unsigned i=0;i<8;++i)if(codes[i]>4095u)return false;
    return true;
}
papaya_status_t papaya_dac_write_codes(const uint16_t codes[8])
{
    if(rt_owned)return PAPAYA_BUSY;
    if(!started)return PAPAYA_NOT_INITIALIZED;
    if(!valid_codes(codes))return PAPAYA_INVALID_ARGUMENT;
    if(!spi1_dac_frame(codes)){started=false;return PAPAYA_IO_ERROR;}
    return PAPAYA_OK;
}
papaya_status_t papaya_dac_acquire(void)
{
    if(rt_owned)return PAPAYA_BUSY;
    if(!started)return PAPAYA_NOT_INITIALIZED;
    rt_owned=true;
    return PAPAYA_OK;
}
papaya_status_t papaya_dac_write_codes_until(const uint16_t codes[8],uint32_t deadline)
{
    if(!rt_owned||!started)return PAPAYA_NOT_INITIALIZED;
    if(!valid_codes(codes))return PAPAYA_INVALID_ARGUMENT;
    if((int32_t)(deadline-papaya_cycles())<=200)return PAPAYA_TIMEOUT;
    if(!spi1_dac_frame_rt(codes,deadline)){
        started=false;
        return (int32_t)(deadline-papaya_cycles())<=200?PAPAYA_TIMEOUT:PAPAYA_IO_ERROR;
    }
    return PAPAYA_OK;
}
papaya_status_t papaya_dac_release(void)
{
    if(!rt_owned)return PAPAYA_NOT_INITIALIZED;
    rt_owned=false;
    return PAPAYA_OK;
}
