#include "controls_state.h"
void controls_state_begin(controls_state_t *s,uint8_t ab,uint8_t buttons,uint32_t now)
{
    s->ab=ab&3u; s->held=s->raw=buttons&3u; s->quarter=0;
    s->changed[0]=s->changed[1]=now;
}
void controls_state_poll(controls_state_t *s,uint8_t ab,uint8_t buttons,uint32_t now,uint32_t debounce,papaya_controls_event_t *e)
{
    static const int8_t q[16]={0,1,-1,0,-1,0,0,1,1,0,0,-1,0,-1,1,0};
    e->rotation=0; e->pressed=0; e->released=0;
    ab&=3u;
    if ((s->ab^ab)==3u) s->quarter=0; /* skipped/invalid transition */
    else s->quarter+=q[(s->ab<<2)|ab];
    s->ab=ab;
    if (s->quarter>=4) { e->rotation=1; s->quarter=0; }
    else if (s->quarter<=-4) { e->rotation=-1; s->quarter=0; }
    for (unsigned i=0;i<2;++i) {
        uint8_t mask=1u<<i;
        if ((s->raw^buttons)&mask) { s->raw^=mask; s->changed[i]=now; }
        if (((s->held^s->raw)&mask)&&(uint32_t)(now-s->changed[i])>=debounce) {
            s->held^=mask;
            if (s->held&mask) e->pressed|=mask; else e->released|=mask;
        }
    }
    e->held=s->held;
}
