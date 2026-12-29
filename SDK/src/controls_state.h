#ifndef PAPAYA_CONTROLS_STATE_H
#define PAPAYA_CONTROLS_STATE_H
#include "papaya/controls.h"
typedef struct {
    uint32_t changed[2];
    uint8_t raw,held,ab;
    int8_t quarter;
} controls_state_t;
void controls_state_begin(controls_state_t *s,uint8_t ab,uint8_t buttons,uint32_t now);
void controls_state_poll(controls_state_t *s,uint8_t ab,uint8_t buttons,uint32_t now,uint32_t debounce,papaya_controls_event_t *e);
#endif
