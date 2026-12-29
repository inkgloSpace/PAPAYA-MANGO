#ifndef PAPAYA_CV_H
#define PAPAYA_CV_H
#include "papaya/platform.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { PAPAYA_CV_COUNT=4, PAPAYA_CV_RAW_MAX=4095 };
typedef struct {
    uint16_t raw[PAPAYA_CV_COUNT]; /* A, B, C, D; inverting analog input */
    uint32_t captured_cycles;     /* snapshot read time, not ADC conversion time */
} papaya_cv_snapshot_t;
/* ADC1 + DMA2 Stream0 Channel0. Reports raw codes; no voltage calibration. */
papaya_status_t papaya_cv_init(void);
/* Latest complete four-channel scan; repeated calls may return the same scan. */
papaya_status_t papaya_cv_read(papaya_cv_snapshot_t *snapshot);
/* Stop the ADC and DMA. No persistent data is touched. */
papaya_status_t papaya_cv_stop(void);
#ifdef __cplusplus
}
#endif
#endif
