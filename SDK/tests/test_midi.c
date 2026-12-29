#include <assert.h>
#include "midi_state.h"
static midi_byte_t b(uint8_t byte,uint32_t at){midi_byte_t v={at,byte};return v;}
static void event(midi_parser_t *p,uint8_t input,uint32_t ts,uint8_t status,uint8_t d1,uint8_t d2,uint8_t count)
{
    papaya_midi_event_t e;
    assert(midi_parse(p,b(input,ts),&e));
    assert(e.status==status&&e.data1==d1&&e.data2==d2&&e.data_count==count&&e.timestamp_us==ts);
}
static void no(midi_parser_t *p,uint8_t value){papaya_midi_event_t e;assert(!midi_parse(p,b(value,0),&e));}
int main(void)
{
    midi_parser_t p; midi_parser_reset(&p);
    no(&p,60);no(&p,0x90);no(&p,60);
    event(&p,0xF8,10,0xF8,0,0,0);
    event(&p,100,20,0x90,60,100,2);
    no(&p,61);event(&p,0,30,0x90,61,0,2);
    no(&p,0x8F);no(&p,61);event(&p,0,31,0x8F,61,0,2);
    no(&p,0xB4);no(&p,74);event(&p,127,32,0xB4,74,127,2);
    no(&p,0xC7);event(&p,3,40,0xC7,3,0,1);event(&p,4,41,0xC7,4,0,1);
    no(&p,0xD0);event(&p,127,42,0xD0,127,0,1);
    no(&p,0xE1);no(&p,0);event(&p,64,43,0xE1,0,64,2);
    no(&p,0xF2);no(&p,1);event(&p,0xFA,44,0xFA,0,0,0);event(&p,2,45,0xF2,1,2,2);
    no(&p,60);no(&p,100); /* common cancels running status */
    no(&p,0xF1);event(&p,0x23,46,0xF1,0x23,0,1);
    no(&p,0xF3);event(&p,0x12,47,0xF3,0x12,0,1);
    event(&p,0xF6,48,0xF6,0,0,0);
    no(&p,0xF0);no(&p,0x7D);event(&p,0xFC,49,0xFC,0,0,0);no(&p,0xF9);no(&p,0xFD);
    no(&p,0x01);no(&p,0xF7);no(&p,0x01);
    no(&p,0x90);no(&p,60);no(&p,0xB0);no(&p,1);event(&p,2,50,0xB0,1,2,2); /* interrupted message */
    no(&p,0xF4);no(&p,0xF5);no(&p,1);no(&p,2);
    for(unsigned ch=0;ch<16;++ch)
        for(unsigned type=8;type<=14;++type){
            unsigned s=type*16+ch;no(&p,s);
            if(type==12||type==13)event(&p,5,51,s,5,0,1);
            else{no(&p,5);event(&p,6,52,s,5,6,2);}
        }
    event(&p,0xFB,53,0xFB,0,0,0);event(&p,0xFE,54,0xFE,0,0,0);event(&p,0xFF,55,0xFF,0,0,0);
    midi_parser_reset(&p);no(&p,1);no(&p,2);
    midi_rx_queue_t rx;
    midi_rx_reset(&rx);
    midi_byte_t out;
    assert(!midi_rx_pop(&rx,&out));
    /* Force monotonic index rollover and fill/drain order. */
    atomic_store(&rx.head,UINT32_MAX-63);atomic_store(&rx.tail,UINT32_MAX-63);
    for(unsigned i=0;i<128;++i)assert(midi_rx_push(&rx,b((uint8_t)i,i)));
    assert(!midi_rx_push(&rx,b(1,0)));
    for(unsigned i=0;i<128;++i){assert(midi_rx_pop(&rx,&out));assert(out.byte==i&&out.at==i);}
    assert(!midi_rx_pop(&rx,&out));
    assert(midi_rx_push(&rx,b(42,1)));midi_rx_discard(&rx);assert(!midi_rx_pop(&rx,&out));
    midi_tx_queue_t tx;midi_tx_reset(&tx);uint8_t byte,packet[3]={0x90,60,100};
    atomic_store(&tx.head,UINT32_MAX-63);atomic_store(&tx.tail,UINT32_MAX-63);
    for(unsigned i=0;i<42;++i)assert(midi_tx_push(&tx,packet,3));
    assert(!midi_tx_push(&tx,packet,3)); /* no partial message */
    for(unsigned i=0;i<126;++i){assert(midi_tx_pop(&tx,&byte));assert(byte==packet[i%3]);}
    assert(midi_tx_empty(&tx));assert(!midi_tx_pop(&tx,&byte));
    assert(!midi_tx_push(&tx,packet,0));assert(!midi_tx_push(&tx,packet,129));
    return 0;
}
