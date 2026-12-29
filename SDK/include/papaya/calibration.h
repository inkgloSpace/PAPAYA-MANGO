#ifndef PAPAYA_CALIBRATION_H
#define PAPAYA_CALIBRATION_H
#include "papaya/platform.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    uint8_t output_valid_mask;    /* bits 0..7 */
    uint8_t input_valid_mask;     /* bits 0..3 */
    uint8_t output_corrected_mask;
    uint8_t input_extended_mask;
} papaya_calibration_info_t;
/* Read and validate the device's existing calibration before starting DAC.
 * The cached data is immutable. No persistent write operation is available. */
papaya_status_t papaya_calibration_load(void);
papaya_status_t papaya_calibration_info(papaya_calibration_info_t *info);
/* Convert a raw 12-bit input reading to calibrated millivolts (-10000..10000). */
papaya_status_t papaya_calibration_input_mv(uint8_t channel,uint16_t raw,int32_t *mv);
#ifdef __cplusplus
}
#endif
#endif
