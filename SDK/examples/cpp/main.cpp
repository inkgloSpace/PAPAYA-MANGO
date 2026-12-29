#include "papaya/display.h"
#include "papaya/controls.h"
/* Native C++ class with no dynamic allocation. The SDK exposes C APIs;
   developers choose their own application structure. */
class Panel {
    unsigned selection_;
public:
    Panel():selection_(0){}
    void move(int step){selection_=(selection_+8u+(unsigned)step)%8u;}
    papaya_status_t draw() const{
        for(unsigned i=0;i<8;++i){
            papaya_status_t r=papaya_display_fill_rect(12+i*28,100,24,24,i==selection_?0xFFE0:0x4208);
            if(r!=PAPAYA_OK)return r;
        }
        return PAPAYA_OK;
    }
};
static Panel panel;
extern "C" int main(void)
{
    if(papaya_platform_init()!=PAPAYA_OK||papaya_display_init()!=PAPAYA_OK||
       papaya_controls_init()!=PAPAYA_OK)for(;;)__asm volatile("wfi");
    (void)papaya_display_text(18,20,&papaya_font_5x7,"C++",3,3,0xFFFF,0);
    (void)panel.draw();
    for(;;){
        papaya_controls_event_t e;
        if(papaya_controls_poll(&e)!=PAPAYA_OK)for(;;)__asm volatile("wfi");
        if(e.rotation){panel.move(e.rotation);(void)panel.draw();}
    }
}
