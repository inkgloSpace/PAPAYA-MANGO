#include "papaya/midi.h"
#include "midi_state.h"
#include "registers.h"
#include "clock_config.h"
#define USART1_BASE 0x40011000u
#define U_SR REG32(USART1_BASE)
#define U_DR REG32(USART1_BASE+4u)
#define U_BRR REG32(USART1_BASE+8u)
#define U_CR1 REG32(USART1_BASE+12u)
#define U_CR2 REG32(USART1_BASE+16u)
#define U_CR3 REG32(USART1_BASE+20u)
#define IRQ_MASK (1u<<5) /* USART1 external IRQ 37 */
#define NVIC_ISER1 REG32(0xE000E104u)
#define NVIC_ICER1 REG32(0xE000E184u)
#define NVIC_ICPR1 REG32(0xE000E284u)
#define RXNE (1u<<5)
#define TC (1u<<6)
#define TXE (1u<<7)
#define ERRORS 15u
static midi_rx_queue_t rx;
static midi_tx_queue_t tx;
static midi_parser_t parser;
static _Atomic uint32_t received,lost,errors,sent,rejected;
static uint32_t observed_lost;
static bool initialized;
static void af7(unsigned pin)
{
    unsigned shift=(pin%8u)*4u;
    REG32(GPIOA+0x24u)=(REG32(GPIOA+0x24u)&~(15u<<shift))|(7u<<shift);
    REG32(GPIOA+4u)&=~(1u<<pin);
    gpio_mode(GPIOA,pin,2u,pin==10u?1u:0u);
}
static uint32_t loss_count(void){return atomic_load_explicit(&lost,memory_order_acquire);}
static bool recover_rx_on_loss(void)
{
    uint32_t current=loss_count();
    if(observed_lost==current)return false;
    midi_rx_discard(&rx);
    midi_parser_reset(&parser);
    observed_lost=current;
    return true;
}
papaya_status_t papaya_midi_init(void)
{
    uint32_t now;
    if(!papaya_platform_ready()||papaya_time_us(&now)!=PAPAYA_OK)return PAPAYA_NOT_INITIALIZED;
    if(initialized)return PAPAYA_OK;
    if(papaya_core_hz()!=CORE_HZ)return PAPAYA_INVALID_ARGUMENT;
    NVIC_ICER1=IRQ_MASK;
    RCC_AHB1ENR|=1u; RCC_APB2ENR|=1u<<4; (void)RCC_APB2ENR;
    U_CR1=0;
    RCC_APB2RSTR|=1u<<4; RCC_APB2RSTR&=~(1u<<4);
    /* Establish an idle-high TX output, then give it to USART1. */
    gpio_output(GPIOA,9,1); af7(9); af7(10);
    U_BRR=APB2_HZ/31250u; /* oversampling by 16 */
    U_CR2=0; U_CR3=1u; /* EIE */
    midi_rx_reset(&rx); midi_tx_reset(&tx); midi_parser_reset(&parser);
    atomic_store(&received,0);atomic_store(&lost,0);atomic_store(&errors,0);
    atomic_store(&sent,0);atomic_store(&rejected,0); observed_lost=0;
    (void)U_SR; (void)U_DR;
    REG8(0xE000E400u+37u)=0x80u;
    NVIC_ICPR1=IRQ_MASK;
    initialized=true;
    U_CR1=(1u<<13)|(1u<<5)|(1u<<3)|(1u<<2); /* UE RXNEIE TE RE */
    NVIC_ISER1=IRQ_MASK;
    __asm volatile("dsb\nisb" ::: "memory");
    return PAPAYA_OK;
}
void USART1_IRQHandler(void)
{
    uint32_t sr=U_SR;
    if(sr&(RXNE|ERRORS)){
        uint8_t value=(uint8_t)U_DR; /* SR then DR clears F4 RX error flags */
        if(sr&ERRORS){
            atomic_fetch_add_explicit(&errors,1,memory_order_relaxed);
            atomic_fetch_add_explicit(&lost,1,memory_order_release);
        }else{
            atomic_fetch_add_explicit(&received,1,memory_order_relaxed);
            midi_byte_t b={REG32(TIM5_BASE+0x24u),value};
            if(!midi_rx_push(&rx,b))atomic_fetch_add_explicit(&lost,1,memory_order_release);
        }
    }
    if((sr&TXE)&&(U_CR1&TXE)){
        uint8_t value;
        if(midi_tx_pop(&tx,&value)){
            U_DR=value;
            atomic_fetch_add_explicit(&sent,1,memory_order_relaxed);
        }else U_CR1&=~TXE;
    }
}
papaya_status_t papaya_midi_read(papaya_midi_event_t *event)
{
    if(!event)return PAPAYA_INVALID_ARGUMENT;
    if(!initialized)return PAPAYA_NOT_INITIALIZED;
    if(recover_rx_on_loss())return PAPAYA_IO_ERROR;
    midi_byte_t b;
    for(unsigned n=0;n<32u&&midi_rx_pop(&rx,&b);++n){
        papaya_midi_event_t e;
        bool complete=midi_parse(&parser,b,&e);
        if(recover_rx_on_loss())return PAPAYA_IO_ERROR;
        if(complete){*event=e;return PAPAYA_OK;}
    }
    return recover_rx_on_loss()?PAPAYA_IO_ERROR:PAPAYA_BUSY;
}
papaya_status_t papaya_midi_send(uint8_t status,uint8_t data1,uint8_t data2)
{
    if(!initialized)return PAPAYA_NOT_INITIALIZED;
    int n=midi_data_count(status);
    if(n<0||(n>=1&&data1>127)||(n==2&&data2>127))return PAPAYA_INVALID_ARGUMENT;
    uint8_t bytes[3]={status,data1,data2};
    if(!midi_tx_push(&tx,bytes,1u+(uint32_t)n)){
        atomic_fetch_add_explicit(&rejected,1,memory_order_relaxed);
        return PAPAYA_BUSY;
    }
    U_CR1|=TXE; /* enable TXEIE after whole message publication */
    return PAPAYA_OK;
}
papaya_status_t papaya_midi_stats(papaya_midi_stats_t *stats)
{
    if(!stats)return PAPAYA_INVALID_ARGUMENT;
    if(!initialized)return PAPAYA_NOT_INITIALIZED;
    stats->rx_bytes=atomic_load(&received); stats->rx_lost=atomic_load(&lost);
    stats->rx_errors=atomic_load(&errors);
    stats->tx_bytes=atomic_load(&sent); stats->tx_rejected=atomic_load(&rejected);
    return PAPAYA_OK;
}
papaya_status_t papaya_midi_stop(void)
{
    if(!initialized)return PAPAYA_NOT_INITIALIZED;
    if(!midi_tx_empty(&tx)||!(U_SR&TC))return PAPAYA_BUSY;
    NVIC_ICER1=IRQ_MASK;
    __asm volatile("dsb\nisb" ::: "memory");
    U_CR1=0; U_CR3=0;
    gpio_output(GPIOA,9,1);
    NVIC_ICPR1=IRQ_MASK;
    initialized=false;
    return PAPAYA_OK;
}
