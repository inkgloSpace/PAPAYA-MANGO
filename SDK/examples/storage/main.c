#include "papaya/display.h"
#include "papaya/controls.h"
#include "papaya/storage.h"
#include <string.h>
/* This example owns key 0, schema 1, a single unsigned byte.
 * It never writes until the encoder is deliberately pressed. */
static uint8_t value;
static void text(unsigned y,const char *str){
    size_t n=0;while(str[n])n++;
    (void)papaya_display_text(10,(uint16_t)y,&papaya_font_5x7,str,n,2,0xffff,0);
}
static void screen(const char *status){
    (void)papaya_display_fill_rect(0,0,240,240,0);
    text(20,"PRESET STORAGE");text(52,"TURN: CHANGE");
    text(78,"CLICK: SAVE");text(104,"FN: LOAD");
    char v[]="VALUE: 000";v[7]=(char)('0'+value/100);v[8]=(char)('0'+value/10%10);v[9]=(char)('0'+value%10);
    text(144,v);text(188,status);
}
static const char *transfer(bool save){
    papaya_storage_status_t s=papaya_storage_open();if(s!=PAPAYA_STORAGE_OK)return "OPEN FAILED";
    if(save)s=papaya_storage_save(0,1,"Demo preset",&value,1);
    else {papaya_storage_info_t meta;uint8_t next=0;
        s=papaya_storage_load(0,&next,sizeof next,&meta);
        if(s==PAPAYA_STORAGE_OK){if(meta.schema==1&&meta.length==1)value=next;else s=PAPAYA_STORAGE_INVALID;}
    }
    (void)papaya_storage_close();
    if(s==PAPAYA_STORAGE_OK)return save?"SAVED":"LOADED";
    if(s==PAPAYA_STORAGE_NOT_FOUND)return "NO SAVED PRESET";
    if(s==PAPAYA_STORAGE_FULL)return "STORAGE FULL";
    return "PRESET ERROR";
}
int main(void){
    if(papaya_platform_init()!=PAPAYA_OK||papaya_display_init()!=PAPAYA_OK||papaya_controls_init()!=PAPAYA_OK)
        for(;;)__asm volatile("wfi");
    screen("READY");
    for(;;){
        papaya_controls_event_t e;if(papaya_controls_poll(&e)!=PAPAYA_OK)continue;
        if(e.rotation){value=(uint8_t)(value+e.rotation);screen("EDITED");}
        if(e.pressed&PAPAYA_BUTTON_ENCODER)screen(transfer(true));
        else if(e.pressed&PAPAYA_BUTTON_FN)screen(transfer(false));
        (void)papaya_delay_ms(1);
    }
}
