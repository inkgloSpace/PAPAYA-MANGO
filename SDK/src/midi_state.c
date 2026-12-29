#include "midi_state.h"
#define MASK (MIDI_QUEUE_CAPACITY-1u)
_Static_assert(ATOMIC_INT_LOCK_FREE==2,"MIDI indices require lock-free atomics");
_Static_assert((MIDI_QUEUE_CAPACITY&MASK)==0,"Queue capacity must be a power of two");
void midi_rx_reset(midi_rx_queue_t *q)
{
    atomic_store_explicit(&q->head,0,memory_order_relaxed);
    atomic_store_explicit(&q->tail,0,memory_order_relaxed);
}
bool midi_rx_push(midi_rx_queue_t *q,midi_byte_t byte)
{
    uint32_t h=atomic_load_explicit(&q->head,memory_order_relaxed);
    uint32_t t=atomic_load_explicit(&q->tail,memory_order_acquire);
    if (h-t>=MIDI_QUEUE_CAPACITY) return false;
    q->bytes[h&MASK]=byte;
    atomic_store_explicit(&q->head,h+1u,memory_order_release);
    return true;
}
bool midi_rx_pop(midi_rx_queue_t *q,midi_byte_t *byte)
{
    uint32_t t=atomic_load_explicit(&q->tail,memory_order_relaxed);
    uint32_t h=atomic_load_explicit(&q->head,memory_order_acquire);
    if (t==h) return false;
    *byte=q->bytes[t&MASK];
    atomic_store_explicit(&q->tail,t+1u,memory_order_release);
    return true;
}
void midi_rx_discard(midi_rx_queue_t *q)
{
    uint32_t h=atomic_load_explicit(&q->head,memory_order_acquire);
    atomic_store_explicit(&q->tail,h,memory_order_release);
}
void midi_tx_reset(midi_tx_queue_t *q)
{
    atomic_store_explicit(&q->head,0,memory_order_relaxed);
    atomic_store_explicit(&q->tail,0,memory_order_relaxed);
}
bool midi_tx_push(midi_tx_queue_t *q,const uint8_t *bytes,uint32_t n)
{
    uint32_t h=atomic_load_explicit(&q->head,memory_order_relaxed);
    uint32_t t=atomic_load_explicit(&q->tail,memory_order_acquire);
    if (!n||n>MIDI_QUEUE_CAPACITY-(h-t)) return false;
    for (uint32_t i=0;i<n;++i) q->bytes[(h+i)&MASK]=bytes[i];
    atomic_store_explicit(&q->head,h+n,memory_order_release);
    return true;
}
bool midi_tx_pop(midi_tx_queue_t *q,uint8_t *byte)
{
    uint32_t t=atomic_load_explicit(&q->tail,memory_order_relaxed);
    uint32_t h=atomic_load_explicit(&q->head,memory_order_acquire);
    if (t==h) return false;
    *byte=q->bytes[t&MASK];
    atomic_store_explicit(&q->tail,t+1u,memory_order_release);
    return true;
}
bool midi_tx_empty(midi_tx_queue_t *q)
{
    return atomic_load_explicit(&q->head,memory_order_acquire)==
           atomic_load_explicit(&q->tail,memory_order_acquire);
}
int midi_data_count(uint8_t status)
{
    if(status>=0x80&&status<=0xEF) return (status&0xE0)==0xC0 ? 1 : 2;
    switch(status) {
        case 0xF1: case 0xF3:return 1;
        case 0xF2:return 2;
        case 0xF6:case 0xF8:case 0xFA:case 0xFB:case 0xFC:case 0xFE:case 0xFF:return 0;
        default:return -1;
    }
}
void midi_parser_reset(midi_parser_t *p)
{
    p->running=p->status=p->have=p->need=p->data1=0;p->sysex=false;
}
static bool emit(papaya_midi_event_t *e,uint32_t at,uint8_t status,uint8_t n,uint8_t d1,uint8_t d2)
{
    e->timestamp_us=at;e->status=status;e->data_count=n;e->data1=d1;e->data2=d2;
    return true;
}
bool midi_parse(midi_parser_t *p,midi_byte_t b,papaya_midi_event_t *e)
{
    uint8_t v=b.byte;
    if(v>=0xF8) return midi_data_count(v)==0&&emit(e,b.at,v,0,0,0); /* realtime never changes parser */
    if(v&0x80u){
        p->status=p->need=p->have=0;
        p->running=0;
        p->sysex=v==0xF0;
        int n=midi_data_count(v);
        if(n<0)return false; /* SysEx, EOX, undefined system common */
        if(v<0xF0)p->running=v;
        if(!n)return emit(e,b.at,v,0,0,0);
        p->status=v;p->need=(uint8_t)n;
        return false;
    }
    if(p->sysex)return false;
    if(!p->status){
        if(!p->running)return false;
        p->status=p->running;p->need=(uint8_t)midi_data_count(p->running);p->have=0;
    }
    if(p->need==2&&p->have==0){p->data1=v;p->have=1;return false;}
    uint8_t status=p->status,n=p->need,d1=n==2?p->data1:v,d2=n==2?v:0;
    p->status=p->need=p->have=0;
    return emit(e,b.at,status,n,d1,d2);
}
