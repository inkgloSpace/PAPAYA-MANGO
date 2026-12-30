#ifndef PAPAYA_DAC_H
#define PAPAYA_DAC_H
#include "papaya/calibration.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { PAPAYA_DAC_COUNT=8 };
typedef enum { PAPAYA_DAC_0_5V, PAPAYA_DAC_0_10V, PAPAYA_DAC_BIPOLAR_5V } papaya_dac_range_t;
/* Initialize all eight channels at calibrated zero; requires valid calibration
 * on every output. The range array is copied and fixed until reset. */
papaya_status_t papaya_dac_init(const papaya_dac_range_t ranges[PAPAYA_DAC_COUNT]);
/* Validate all eight commanded voltages before staging or latching any frame.
 * Foreground-only; all outputs latch together. */
papaya_status_t papaya_dac_write(const int32_t mv[PAPAYA_DAC_COUNT]);
papaya_status_t papaya_dac_zero(void);
/* Optional foreground shutdown: stop scheduling and release the realtime
 * writer first; latches calibrated zero and releases shared SPI1. Re-init
 * with the same ranges to resume. On failure do not start storage. */
papaya_status_t papaya_dac_stop(void);
/* Caller-owned converter frames, no fixed table or sample rate.
   Encode preserves calibration and configured range. Codes are 0..4095. */
papaya_status_t papaya_dac_encode(unsigned channel,int32_t mv,uint16_t *code);
papaya_status_t papaya_dac_encode_frame(const int32_t mv[8],uint16_t codes[8]);
/* Optional immutable caller-owned calibration curve (no hidden RAM).
   Prepare after DAC init in foreground, then encode from this curve in
   foreground or ISR. Exact same millivolt-to-12-bit conversion as encode().
   Treat the prepared structure as opaque; keep it initialized and immutable. */
typedef struct {
    uint16_t codes[181];
    papaya_dac_range_t range;
    bool nonlinear;
} papaya_dac_curve_t;
papaya_status_t papaya_dac_prepare_curve(unsigned channel,papaya_dac_curve_t *curve);
papaya_status_t papaya_dac_curve_encode(const papaya_dac_curve_t *curve,int32_t mv,uint16_t *code);
/* Raw codes bypass voltage-range conversion. Verify actual voltage limits.
   The caller owns scheduling; this synchronous form is foreground-only. */
papaya_status_t papaya_dac_write_codes(const uint16_t codes[8]);
/* Exclusive writer session: foreground writes/init are blocked until release.
   Acquire/release in foreground; stop the writer before releasing.
   A single writer can use the timed form in any interrupt or foreground.
   Deadline is an absolute DWT counter timestamp, <2^31 cycles ahead.
   Transfer failure invalidates the DAC until reinitialized. */
papaya_status_t papaya_dac_acquire(void);
papaya_status_t papaya_dac_write_codes_until(const uint16_t codes[8],uint32_t deadline_cycles);
papaya_status_t papaya_dac_release(void);
#ifdef __cplusplus
}
#endif
#endif
