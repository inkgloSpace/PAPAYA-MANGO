#ifndef PAPAYA_MIDI_STATE_H
#define PAPAYA_MIDI_STATE_H
#include "papaya/midi.h"
#include <stdatomic.h>
enum { MIDI_QUEUE_CAPACITY=128 };
typedef struct { uint32_t at; uint8_t byte; } midi_byte_t;
typedef struct {
    midi_byte_t bytes[MIDI_QUEUE_CAPACITY];
    _Atomic uint32_t head,tail;
} midi_rx_queue_t;
typedef struct {
    uint8_t bytes[MIDI_QUEUE_CAPACITY];
    _Atomic uint32_t head,tail;
} midi_tx_queue_t;
typedef struct {
    uint8_t running,status,have,need,data1;
    bool sysex;
} midi_parser_t;
void midi_rx_reset(midi_rx_queue_t *q);
bool midi_rx_push(midi_rx_queue_t *q,midi_byte_t byte);
bool midi_rx_pop(midi_rx_queue_t *q,midi_byte_t *byte);
void midi_rx_discard(midi_rx_queue_t *q);
void midi_tx_reset(midi_tx_queue_t *q);
bool midi_tx_push(midi_tx_queue_t *q,const uint8_t *bytes,uint32_t count);
bool midi_tx_pop(midi_tx_queue_t *q,uint8_t *byte);
bool midi_tx_empty(midi_tx_queue_t *q);
int midi_data_count(uint8_t status);
void midi_parser_reset(midi_parser_t *p);
bool midi_parse(midi_parser_t *p,midi_byte_t b,papaya_midi_event_t *e);
#endif
