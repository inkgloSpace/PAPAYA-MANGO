#include "spi1_private.h"
#include "registers.h"
#include "clock_config.h"
#include "storage_pool.h"
#define SPI1 0x40013000u
#define CR1 REG32(SPI1)
#define SR REG32(SPI1+8u)
#define DR8 REG8(SPI1+12u)
#define DR16 (*(volatile uint16_t*)(uintptr_t)(SPI1+12u))
static const unsigned select_pin[4]={2,5,6,7};
enum owner { NONE,CAL,DAC,STORE };
static enum owner bus;
static bool wait_sr(uint32_t mask,uint32_t value)
{for(unsigned n=0;n<100000u;++n)if((SR&mask)==value)return true;return false;}
static bool idle(void){return wait_sr(0x82u,2u);}
static void inactive(void)
{
    REG32(GPIOB+0x18u)=(1u<<2)|(1u<<5)|(1u<<6)|(1u<<7)|(1u<<26);
    gpio_write(GPIOC,13,1);
}
static void setup(bool dac)
{
    RCC_AHB1ENR|=7u;RCC_APB2ENR|=1u<<12;(void)RCC_APB2ENR;
    inactive();
    for(unsigned i=0;i<4;++i)gpio_output(GPIOB,select_pin[i],1);
    gpio_output(GPIOB,10,0);gpio_output(GPIOC,13,1);
    RCC_APB2RSTR|=1u<<12;RCC_APB2RSTR&=~(1u<<12);
    /* AF5 SPI1; same AF number as SPI2. */
    gpio_af_spi2(GPIOA,5);gpio_af_spi2(GPIOA,7);gpio_af_spi2(GPIOB,4);
    CR1=(1u<<9)|(1u<<8)|(1u<<2)|(dac?((1u<<11)|SPI_DAC_BR):SPI_NOR_BR);
    CR1|=1u<<6;
}
static bool byte(uint8_t out,uint8_t *in)
{
    if(!wait_sr(2u,2u))return false;
    DR8=out;
    if(!wait_sr(1u,1u))return false;
    *in=DR8;return true;
}
static bool read_command(uint8_t cmd,bool addressed,uint32_t addr,uint8_t *out,size_t n)
{
    if((bus!=CAL&&bus!=STORE)||!idle())return false;
    uint8_t dummy;
    gpio_write(GPIOC,13,0);
    bool ok=byte(cmd,&dummy);
    if(addressed)for(int shift=16;shift>=0&&ok;shift-=8)ok=byte((uint8_t)(addr>>shift),&dummy);
    for(size_t i=0;i<n&&ok;++i)ok=byte(0xFFu,&out[i]);
    if(!idle())ok=false;
    gpio_write(GPIOC,13,1);
    return ok;
}
papaya_status_t spi1_cal_begin(void)
{
    if(!papaya_platform_ready())return PAPAYA_NOT_INITIALIZED;
    if(bus!=NONE)return PAPAYA_BUSY;
    setup(false);bus=CAL;uint8_t id[3],status;
    if(!read_command(0x9F,false,0,id,3)||id[0]!=0xEF||id[1]!=0x40||id[2]!=0x18||
       !read_command(0x05,false,0,&status,1)||(status&1u)){
        spi1_cal_end();return PAPAYA_IO_ERROR;
    }
    return PAPAYA_OK;
}
static bool inside(uint32_t a,size_t n,uint32_t start,uint32_t end)
{return a>=start&&a<end&&n>0&&n<=end-a;}
bool spi1_cal_read(void *ctx,uint32_t address,uint8_t *data,size_t n)
{
    (void)ctx;
    if(!data||!(inside(address,n,0,0x2000u)||inside(address,n,0x10000u,0x110000u)||
       inside(address,n,0x807000u,0x907000u)))return false;
    return read_command(0x03,true,address,data,n);
}
void spi1_cal_end(void)
{
    if(bus!=CAL)return;
    inactive();CR1&=~(1u<<6);bus=NONE;
}
papaya_status_t spi1_dac_begin(void)
{
    if(!papaya_platform_ready())return PAPAYA_NOT_INITIALIZED;
    if(bus==CAL||bus==STORE)return PAPAYA_BUSY;
    setup(true);bus=DAC;return PAPAYA_OK;
}
bool spi1_dac_frame(const uint16_t codes[8])
{
    if(bus!=DAC)return false;
    if(!idle())goto fail;
    for(unsigned ch=0;ch<8;++ch){
        unsigned pin=select_pin[ch/2u];
        gpio_write(GPIOB,pin,0);
#ifdef PAPAYA_RT_CLOCK
        __asm volatile("nop\nnop\nnop\nnop\nnop\nnop\nnop\nnop" ::: "memory");
#endif
        if(!wait_sr(2u,2u))goto fail;
        DR16=(uint16_t)((ch&1u?0x9000u:0x1000u)|codes[ch]);
        if(!wait_sr(1u,1u))goto fail;
        (void)DR16;
        if(!idle())goto fail;
#ifdef PAPAYA_RT_CLOCK
        __asm volatile("nop\nnop\nnop\nnop" ::: "memory");
#endif
        gpio_write(GPIOB,pin,1);
    }
    /* Allow setup, then pulse the inverting LDAC driver only after all 8 writes. */
#ifdef PAPAYA_RT_CLOCK
    __asm volatile("nop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop" ::: "memory");
#else
    __asm volatile("nop\nnop\nnop\nnop" ::: "memory");
#endif
    gpio_write(GPIOB,10,1);
#ifdef PAPAYA_RT_CLOCK
    __asm volatile("nop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop" ::: "memory");
#else
    __asm volatile("nop\nnop\nnop\nnop\nnop\nnop\nnop\nnop" ::: "memory");
#endif
    gpio_write(GPIOB,10,0);
    return true;
fail:
    inactive();
    CR1&=~(1u<<6);
    return false;
}

static bool before_deadline(uint32_t deadline)
{return (int32_t)(deadline-DWT_CYCCNT)>0;}
static bool wait_rt(uint32_t mask,uint32_t value,uint32_t deadline)
{
    /* Independent iteration limit also bounds a stopped DWT counter. */
    for(unsigned n=0;n<5000u;++n){
        if(!before_deadline(deadline))return false;
        if((SR&mask)==value)return true;
    }
    return false;
}
bool spi1_dac_frame_rt(const uint16_t codes[8],uint32_t deadline)
{
    if(bus!=DAC)return false;
    if(!wait_rt(0x82u,2u,deadline))goto fail;
    for(unsigned ch=0;ch<8;++ch){
        unsigned pin=select_pin[ch/2u];
        gpio_write(GPIOB,pin,0);
        __asm volatile("nop\nnop\nnop\nnop\nnop\nnop\nnop\nnop" ::: "memory");
        if(!wait_rt(2u,2u,deadline))goto fail;
        DR16=(uint16_t)((ch&1u?0x9000u:0x1000u)|codes[ch]);
        if(!wait_rt(1u,1u,deadline))goto fail;
        (void)DR16;
        if(!wait_rt(0x82u,2u,deadline))goto fail;
        __asm volatile("nop\nnop\nnop\nnop" ::: "memory");
        gpio_write(GPIOB,pin,1);
    }
    /* Check again with maskable interrupts suspended so a higher-priority
       handler cannot delay the final latch after the deadline check. */
    uint32_t primask;
    __asm volatile("mrs %0,primask\ncpsid i":"=r"(primask)::"memory");
    if(!before_deadline(deadline-200u)){
        __asm volatile("msr primask,%0"::"r"(primask):"memory");
        goto fail;
    }
    __asm volatile("nop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop" ::: "memory");
    gpio_write(GPIOB,10,1);
    __asm volatile("nop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop\nnop" ::: "memory");
    gpio_write(GPIOB,10,0);
    __asm volatile("msr primask,%0"::"r"(primask):"memory");
    return true;
fail:
    inactive();CR1&=~(1u<<6);
    return false;
}

/* Explicit stopped-DAC storage ownership. No storage path runs in the
 * sample ISR; the existing DAC frame/RT implementation is unchanged. */
void spi1_dac_end(void)
{
    if(bus!=DAC)return;
    inactive();CR1&=~(1u<<6);bus=NONE;
}
papaya_status_t spi1_store_begin(void)
{
    if(!papaya_platform_ready())return PAPAYA_NOT_INITIALIZED;
    if(bus!=NONE)return PAPAYA_BUSY;
    setup(false);bus=STORE;uint8_t id[3],status;
    if(!read_command(0x9F,false,0,id,3)||id[0]!=0xEF||id[1]!=0x40||id[2]!=0x18||
       !read_command(0x05,false,0,&status,1)||(status&1u)){
        spi1_store_end();return PAPAYA_IO_ERROR;
    }
    return PAPAYA_OK;
}
void spi1_store_end(void)
{
    if(bus!=STORE)return;
    inactive();CR1&=~(1u<<6);bus=NONE;
}
bool spi1_store_read(void *ctx,uint32_t off,void *data,size_t n)
{
    (void)ctx;
    return bus==STORE&&data&&papaya_pool_range(off,n)&&
        read_command(0x03,true,PAPAYA_STORAGE_POOL_BASE+off,data,n);
}
static bool store_enable(void)
{
    uint8_t status;
    return bus==STORE&&read_command(5,false,0,&status,1)&&!(status&1u)&&
        read_command(6,false,0,NULL,0)&&read_command(5,false,0,&status,1)&&(status&3u)==2u;
}
static bool store_wait(void)
{
    uint32_t start=papaya_cycles(),limit=papaya_core_hz();uint8_t status;
    for(unsigned n=0;n<2000000u;n++){
        if((uint32_t)(papaya_cycles()-start)>limit||!read_command(5,false,0,&status,1))return false;
        if(!(status&1u))return !(status&2u);
    }
    return false;
}
bool spi1_store_program(void *ctx,uint32_t off,const void *data,size_t n)
{
    (void)ctx;
    if(bus!=STORE||!data||!papaya_pool_range(off,n)||n>256u-(off&255u)||!store_enable()||!idle())return false;
    uint8_t dummy;uint32_t a=PAPAYA_STORAGE_POOL_BASE+off;
    gpio_write(GPIOC,13,0);bool ok=byte(2,&dummy);
    for(int shift=16;shift>=0&&ok;shift-=8)ok=byte((uint8_t)(a>>shift),&dummy);
    const uint8_t *p=data;for(size_t i=0;i<n&&ok;i++)ok=byte(p[i],&dummy);
    if(!idle())ok=false;
    gpio_write(GPIOC,13,1);
    return ok&&store_wait();
}
bool spi1_store_erase(void *ctx,uint32_t off)
{
    (void)ctx;
    return bus==STORE&&!(off&4095u)&&papaya_pool_range(off,4096)&&store_enable()&&
        read_command(0x20,true,PAPAYA_STORAGE_POOL_BASE+off,NULL,0)&&store_wait();
}
