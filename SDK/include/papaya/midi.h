#ifndef PAPAYA_MIDI_H
#define PAPAYA_MIDI_H
#include "papaya/time.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct {
    uint32_t timestamp_us; /* TIM5 timestamp at reception of final byte */
    uint8_t status, data1, data2, data_count;
} papaya_midi_event_t;
typedef struct {
    uint32_t rx_bytes, rx_lost, rx_errors, tx_bytes, tx_rejected;
} papaya_midi_stats_t;
/* USART1, 31250 bps; requires platform and time initialization.
   Enables its USART1 IRQ only; preserves the global interrupt mask.
   Application must enable global interrupts when ready. */
papaya_status_t papaya_midi_init(void);
/* Bounded foreground parser. BUSY if no complete message; IO_ERROR on RX loss. */
papaya_status_t papaya_midi_read(papaya_midi_event_t *event);
/* Enqueue one complete supported message, or BUSY without partial enqueue.
 * For a zero/one-data-byte message, unused data arguments are ignored. */
papaya_status_t papaya_midi_send(uint8_t status,uint8_t data1,uint8_t data2);
/* Stop only once the TX queue and physical shift register are empty. */
papaya_status_t papaya_midi_stop(void);
papaya_status_t papaya_midi_stats(papaya_midi_stats_t *stats);
#ifdef __cplusplus
}
#endif
#endif
