#include "cv_state.h"
int cv_completed_half(uint32_t remaining,uint32_t flags)
{
    if (remaining>8u||!remaining||flags&0x0Du) return -1;
    if (remaining<=4u) return (flags&0x10u) ? 0 : -1;
    return (flags&0x20u) ? 1 : -1;
}
