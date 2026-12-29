#include "papaya/controls.h"
#include "controls_state.h"
#include "registers.h"
static controls_state_t state;
static bool initialized;
static uint8_t encoder(void) { return (REG32(GPIOC+0x10u)>>14)&3u; }
static uint8_t buttons(void)
{
    return ((REG32(GPIOA+0x10u)&(1u<<15))?0u:1u)|
           ((REG32(GPIOB+0x10u)&(1u<<3))?0u:2u);
}
papaya_status_t papaya_controls_init(void)
{
    if (!papaya_platform_ready()) return PAPAYA_NOT_INITIALIZED;
    if (initialized) return PAPAYA_OK;
    RCC_AHB1ENR|=7u; (void)RCC_AHB1ENR;
    gpio_mode(GPIOC,14,0,1); gpio_mode(GPIOC,15,0,1);
    gpio_mode(GPIOA,15,0,1); gpio_mode(GPIOB,3,0,1);
    controls_state_begin(&state,encoder(),buttons(),papaya_cycles());
    initialized=true;
    return PAPAYA_OK;
}
papaya_status_t papaya_controls_poll(papaya_controls_event_t *event)
{
    if (!event) return PAPAYA_INVALID_ARGUMENT;
    if (!initialized) return PAPAYA_NOT_INITIALIZED;
    controls_state_poll(&state,encoder(),buttons(),papaya_cycles(),papaya_core_hz()/50u,event);
    return PAPAYA_OK;
}
