#ifndef PAPAYA_TIMER_H
#define PAPAYA_TIMER_H
#include "papaya/platform.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    uint32_t sample_index;     /* Nominal period index, wraps at 2^32. */
    uint32_t elapsed_periods;  /* Includes coalesced updates. */
    uint32_t deadline_cycles;  /* DWT timestamp of next expected update. */
    uint32_t entry_cycles;
} papaya_timer_tick_t;
/* Return false to stop; no forced catch-up callbacks. */
typedef bool (*papaya_timer_callback_t)(const papaya_timer_tick_t *tick,void *context);
typedef struct {
    uint32_t callbacks,missed,overruns,max_entry_cycles,max_work_cycles;
    uint32_t period_cycles;
    bool running,timebase_fault;
} papaya_timer_stats_t;
/* Optional TIM2 helper. Period in timer/core cycles (2..PAPAYA_TIMER_MAX_PERIOD);
   Guard margin below the half-wrap limit is reserved for timebase sampling.
   A representable period is not a promise of serviceable interrupt cadence. */
#define PAPAYA_TIMER_MAX_PERIOD 0x7fff0000u
/*
   priority 0..15 (0 highest). Frequency = papaya_core_hz()/period_cycles.
   TIM2 is reserved only when using this helper; no DAC dependency.
   Foreground start/stop; start preserves global interrupt mask.
   Callback owns its own execution/fault policy. */
papaya_status_t papaya_timer_start(uint32_t period_cycles,uint8_t priority,
                                  papaya_timer_callback_t callback,void *context);
papaya_status_t papaya_timer_stats(papaya_timer_stats_t *stats);
papaya_status_t papaya_timer_stop(void);
#ifdef __cplusplus
}
#endif
#endif
