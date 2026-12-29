#include "papaya/display.h"
#include "papaya/midi.h"
#include "papaya/controls.h"
/* RX squares: note, CC, realtime, other. Encoder switch sends one test
   note on/off; FN sends CC1 127/0. No automatic MIDI thru. */
static void halt(void){(void)papaya_display_fill_rect(0,0,240,12,0xF800);for(;;)__asm volatile("wfi");}
static bool paint(unsigned i,uint16_t color)
{return papaya_display_fill_rect(20+(i%2u)*110,20+(i/2u)*100,90,80,color)==PAPAYA_OK;}
int main(void)
{
    if(papaya_platform_init()!=PAPAYA_OK||papaya_display_init()!=PAPAYA_OK||
       papaya_controls_init()!=PAPAYA_OK||papaya_time_init()!=PAPAYA_OK)halt();
    static const uint16_t colors[4]={0xFFE0,0x07E0,0x07FF,0xF81F};
    static uint32_t last[4];
    static bool lit[4],painted[5],requested[5],dirty[5];
    static uint32_t cursors[5];
    unsigned next_tile=0;
    bool fault_bar=false;
    for(unsigned i=0;i<4;++i)if(!paint(i,0x2104))halt();
    if(papaya_midi_init()!=PAPAYA_OK)halt();
    __asm volatile("cpsie i" ::: "memory");
    bool note_sent=false,cc_sent=false,note_armed=false,cc_armed=false;
    for(;;){
        papaya_controls_event_t controls;
        if(papaya_controls_poll(&controls)!=PAPAYA_OK)halt();
        bool note_held=(controls.held&PAPAYA_BUTTON_ENCODER)!=0;
        bool cc_held=(controls.held&PAPAYA_BUTTON_FN)!=0;
        if(!note_held)note_armed=true;
        if(!cc_held)cc_armed=true;
        bool note=note_armed&&note_held;
        bool cc=cc_armed&&cc_held;
        if(note!=note_sent){
            papaya_status_t r=papaya_midi_send(note?0x90:0x80,60,note?100:0);
            if(r==PAPAYA_OK)note_sent=note;
            else if(r!=PAPAYA_BUSY)halt();
        }
        if(cc!=cc_sent){
            papaya_status_t r=papaya_midi_send(0xB0,1,cc?127:0);
            if(r==PAPAYA_OK)cc_sent=cc;
            else if(r!=PAPAYA_BUSY)halt();
        }
        for(unsigned n=0;n<32;++n){
            papaya_midi_event_t e;
            papaya_status_t r=papaya_midi_read(&e);
            if(r==PAPAYA_BUSY)break;
            if(r==PAPAYA_IO_ERROR){fault_bar=true;break;}
            if(r!=PAPAYA_OK)halt();
            unsigned k=(e.status<0xA0)?0:(e.status>=0xB0&&e.status<0xC0)?1:e.status>=0xF8?2:3;
            last[k]=e.timestamp_us;
            lit[k]=true;
        }
        uint32_t now;
        if(papaya_time_us(&now)!=PAPAYA_OK)halt();
        for(unsigned i=0;i<4;++i)if(lit[i]&&(uint32_t)(now-last[i])>=150000u){
            lit[i]=false;
        }
        /* One bounded transfer per service iteration. No full-square draw
           may block the parser or encoder while MIDI is active. */
        bool drew=false;
        for(unsigned j=0;j<5;++j){
            unsigned i=(next_tile+j)%5u;
            bool want=i<4?lit[i]:fault_bar;
            if(want!=requested[i]){requested[i]=want;cursors[i]=0;dirty[i]=true;}
            if(!dirty[i]&&want==painted[i])continue;
            uint32_t total=i<4?7200u:2880u;
            papaya_status_t r=i<4?
                papaya_display_fill_slice(20+(i%2u)*110,20+(i/2u)*100,90,80,
                    want?colors[i]:0x2104,128,&cursors[i]):
                papaya_display_fill_slice(0,228,240,12,0xF800,128,&cursors[i]);
            if(r!=PAPAYA_OK)halt();
            if(cursors[i]==total){painted[i]=want;cursors[i]=0;dirty[i]=false;}
            next_tile=(i+1u)%5u;drew=true;break;
        }
        if(!drew&&papaya_delay_ms(1)!=PAPAYA_OK)halt();
    }
}
