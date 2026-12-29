#include <assert.h>
#include "controls_state.h"
int main(void)
{
    controls_state_t s;
    papaya_controls_event_t e;
    controls_state_begin(&s,0,0,0);
    uint8_t forward[]={1,3,2,0},reverse[]={2,3,1,0};
    for (unsigned i=0;i<4;++i) {
        controls_state_poll(&s,forward[i],0,i,20,&e);
        assert(e.rotation==(i==3?1:0));
    }
    for (unsigned i=0;i<4;++i) {
        controls_state_poll(&s,reverse[i],0,4+i,20,&e);
        assert(e.rotation==(i==3?-1:0));
    }
    /* invalid transition and contact bounce must not emit a rotation */
    uint8_t invalid[]={3,0,1,0,2,0};
    for(unsigned i=0;i<6;++i){controls_state_poll(&s,invalid[i],0,8+i,20,&e);assert(!e.rotation);}
    controls_state_poll(&s,0,1,100,20,&e); assert(!e.pressed);
    controls_state_poll(&s,0,0,105,20,&e); assert(!e.pressed);
    controls_state_poll(&s,0,1,110,20,&e); assert(!e.pressed);
    controls_state_poll(&s,0,1,129,20,&e); assert(!e.pressed);
    controls_state_poll(&s,0,1,130,20,&e); assert(e.pressed==1&&e.held==1);
    controls_state_poll(&s,0,3,131,20,&e); assert(!e.pressed&&e.held==1);
    controls_state_poll(&s,0,3,151,20,&e); assert(e.pressed==2&&e.held==3);
    controls_state_poll(&s,0,0,160,20,&e);
    controls_state_poll(&s,0,0,180,20,&e); assert(e.released==3&&!e.held);
    controls_state_begin(&s,0,0,UINT32_MAX-10);
    controls_state_poll(&s,0,1,UINT32_MAX-5,20,&e);assert(!e.pressed);
    controls_state_poll(&s,0,1,14,20,&e);assert(e.pressed==1);
    controls_state_begin(&s,0,2,0);
    controls_state_poll(&s,0,2,50,20,&e);assert(e.held==2&&!e.pressed);
    return 0;
}
