#ifndef PAPAYA_CONTROLS_H
#define PAPAYA_CONTROLS_H
#include "papaya/platform.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { PAPAYA_BUTTON_ENCODER = 1, PAPAYA_BUTTON_FN = 2 };
typedef struct {
    int8_t rotation;    /* +/-1 per complete quadrature cycle, otherwise 0 */
    uint8_t held;       /* debounced button state, bitmask */
    uint8_t pressed;    /* new presses since last poll */
    uint8_t released;   /* new releases since last poll */
} papaya_controls_event_t;
papaya_status_t papaya_controls_init(void);
/* Poll frequently (target <= 1 ms); not an interrupt-backed event queue. */
papaya_status_t papaya_controls_poll(papaya_controls_event_t *event);
#ifdef __cplusplus
}
#endif
#endif
