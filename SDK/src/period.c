#include "papaya/time.h"
papaya_status_t papaya_periods_due(uint32_t now,uint32_t period,uint32_t *anchor,uint32_t *count)
{
    if (!period||!anchor||!count||anchor==count) return PAPAYA_INVALID_ARGUMENT;
    uint32_t due=(uint32_t)(now-*anchor)/period;
    *anchor+=due*period;
    *count=due;
    return PAPAYA_OK;
}
