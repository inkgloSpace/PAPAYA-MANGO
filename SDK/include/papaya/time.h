#ifndef PAPAYA_TIME_H
#define PAPAYA_TIME_H
#include "papaya/platform.h"
#ifdef __cplusplus
extern "C" {
#endif
/* TIM5, free-running 1 MHz nominal, no interrupts. */
papaya_status_t papaya_time_init(void);
papaya_status_t papaya_time_us(uint32_t *now);
/* Advances a periodic anchor by all elapsed periods, never by loop arrival time.
 * Returns count due (0 if not due); period 1..UINT32_MAX. Poll within one wrap.
 * Caller decides whether to skip work, catch up or report a missed deadline. */
papaya_status_t papaya_periods_due(uint32_t now, uint32_t period,
                                  uint32_t *anchor, uint32_t *count);
#ifdef __cplusplus
}
#endif
#endif
