#include <assert.h>
#include "papaya/time.h"
#include "cv_state.h"
int main(void)
{
    uint32_t anchor=1000,count=99;
    assert(papaya_periods_due(1099,100,&anchor,&count)==PAPAYA_OK&&count==0&&anchor==1000);
    assert(papaya_periods_due(1259,100,&anchor,&count)==PAPAYA_OK&&count==2&&anchor==1200);
    assert(papaya_periods_due(1301,100,&anchor,&count)==PAPAYA_OK&&count==1&&anchor==1300);
    anchor=UINT32_MAX-49;
    assert(papaya_periods_due(150,100,&anchor,&count)==PAPAYA_OK&&count==2&&anchor==150);
    anchor=0;
    assert(papaya_periods_due(UINT32_MAX,1,&anchor,&count)==PAPAYA_OK&&count==UINT32_MAX&&anchor==UINT32_MAX);
    assert(papaya_periods_due(0,0,&anchor,&count)==PAPAYA_INVALID_ARGUMENT);
    assert(papaya_periods_due(0,1,&anchor,&anchor)==PAPAYA_INVALID_ARGUMENT);
    assert(papaya_periods_due(0,1,0,&count)==PAPAYA_INVALID_ARGUMENT);
    for(unsigned remaining=1;remaining<=8;++remaining)
        assert(cv_completed_half(remaining,0x30)==(remaining<=4?0:1));
    assert(cv_completed_half(8,0x10)==-1);
    assert(cv_completed_half(4,0x20)==-1);
    assert(cv_completed_half(0,0x30)==-1);
    assert(cv_completed_half(9,0x30)==-1);
    for(unsigned f=1;f<=8;f<<=1)
        if(f&0x0D)assert(cv_completed_half(4,0x30|f)==-1);
    return 0;
}
