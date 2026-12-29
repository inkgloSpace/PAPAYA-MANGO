#ifndef PAPAYA_PLATFORM_H
#define PAPAYA_PLATFORM_H
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum {
    PAPAYA_OK = 0, PAPAYA_INVALID_ARGUMENT, PAPAYA_NOT_INITIALIZED, PAPAYA_TIMEOUT, PAPAYA_BUSY, PAPAYA_IO_ERROR, PAPAYA_CALIBRATION_UNAVAILABLE
} papaya_status_t;
/* Initialize the selected clock profile. Call once before drivers. */
papaya_status_t papaya_platform_init(void);
bool papaya_platform_ready(void);
/* Wrapping core-cycle counter; unsigned subtraction gives elapsed cycles. */
uint32_t papaya_cycles(void);
uint32_t papaya_core_hz(void);
/* Foreground only, 0..1000 ms. */
papaya_status_t papaya_delay_ms(uint32_t ms);
#ifdef __cplusplus
}
#endif
#endif
