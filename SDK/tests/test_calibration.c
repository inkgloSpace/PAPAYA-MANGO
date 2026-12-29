#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "calibration_state.h"
static uint8_t nor[0x1000000],payload[1612];
static uint32_t fail_at=UINT32_MAX;
static void w16(uint8_t*p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static void w32(uint8_t*p,uint32_t v){w16(p,(uint16_t)v);w16(p+2,(uint16_t)(v>>16));}
static uint32_t crc(const uint8_t*p,size_t n)
{
    uint32_t c=UINT32_MAX;
    while(n--)for(unsigned b=0,x=*p++;b<8;++b){bool m=(x^c)&1u;c>>=1;x>>=1;if(m)c^=0xEDB88320u;}
    return ~c;
}
static bool read(void *ctx,uint32_t a,uint8_t*p,size_t n)
{
    (void)ctx;assert(a<=sizeof(nor)&&n<=sizeof(nor)-a);
    if(fail_at>=a&&fail_at-a<n)return false;
    memcpy(p,nor+a,n);return true;
}
static void super(uint32_t at,uint32_t gen,unsigned active,uint32_t tail,bool commit)
{
    uint8_t*p=nor+at;memset(p,0,80);
    w32(p,0x504D5342);w16(p+4,1);w16(p+6,80);w32(p+8,gen);w32(p+12,0x1000000);
    w32(p+20,0x10000);w32(p+24,0x10000);w32(p+28,0x7F7000);w32(p+32,0x807000);w32(p+36,0x7F7000);
    w32(p+40,0xFFE000);w32(p+44,0x1000);w32(p+48,0xFFF000);w32(p+52,0x1000);
    w32(p+(active?60:56),tail);w32(p+64,1);p[68]=(uint8_t)active;
    w32(p+72,crc(p,72));w32(p+76,commit?0x504D5343:UINT32_MAX);
}
static size_t make_payload(unsigned v)
{
    size_t n=v==2?90:v<=4?92:v==5?160:1612;memset(payload,0,sizeof payload);
    w32(payload,0x504D5332);w16(payload+4,(uint16_t)v);w16(payload+6,(uint16_t)n);
    for(unsigned ch=0;ch<8;++ch)for(unsigned a=0;a<4;++a)w16(payload+10+(ch*4+a)*2,(uint16_t)(3800-ch-900*a));
    for(unsigned ch=0;ch<4;++ch){w16(payload+74+4*ch,3900-ch);w16(payload+76+4*ch,150+ch);}
    if(v>=5){for(unsigned ch=0;ch<4;++ch)for(unsigned a=0;a<4;++a)w32(payload+92+(ch*4+a)*4,(3100-ch-850*a)*256);w32(payload+156,15);}
    if(v>=6){payload[160+181*7+1]=253;w32(payload+1608,255);}
    return n;
}
static uint32_t record(uint32_t at,uint32_t gen,size_t bytes,bool commit,uint16_t type,uint16_t flags,uint32_t id)
{
    uint8_t*p=nor+at;memset(p,0,36);w32(p,0x504D4F42);w16(p+4,1);w16(p+6,36);w16(p+8,type);w16(p+10,flags);
    w32(p+12,id);w32(p+16,gen);w32(p+20,(uint32_t)bytes);w32(p+24,crc(payload,bytes));w32(p+28,crc(p,28));
    w32(p+32,commit?0x504D434D:UINT32_MAX);memcpy(p+36,payload,bytes);
    return (36+(uint32_t)bytes+255)&~255u;
}
static void reset(void){memset(nor,255,sizeof nor);fail_at=UINT32_MAX;}
/* Independent formula for the original four-anchor and optional correction curves. */
static int32_t ref_base(const uint16_t *a,int32_t mv)
{
    int i=mv<=0?0:mv<=5000?1:2,x0=-5000+i*5000;
    int32_t diff=((int32_t)a[i+1]-a[i])*(mv-x0);
    return (int32_t)a[i]+(diff-2500)/5000;
}
static int32_t ref_point(const cal_data_t*d,unsigned ch,int i)
{
    int n=i-60,absn=n<0?-n:n;int mv=(absn*1000+6)/12;
    return ref_base(d->output[ch],n<0?-mv:mv)+d->delta[ch][i];
}
static uint16_t ref_code(const cal_data_t*d,unsigned ch,int mv)
{
    uint32_t pos=(uint32_t)(((uint64_t)(mv+5000)*12u*1048576u+500u)/1000u);
    unsigned i=pos>>20,f=pos&0xfffffu;
    int32_t a=ref_point(d,ch,(int)i);
    if(i==180)return (uint16_t)a;
    return (uint16_t)(a-((((uint32_t)(a-ref_point(d,ch,(int)i+1))*f)+0x7ffffu)>>20));
}
int main(int argc,char **argv)
{
    cal_data_t d;papaya_calibration_info_t info;uint16_t code;int32_t mv;
    for(unsigned v=2;v<=6;++v){
        size_t n=make_payload(v);assert(cal_decode(payload,n,&d)==PAPAYA_OK);
        assert(d.version==v&&d.output[7][3]==1093&&d.input[3][1]==153);
        cal_validate(&d,&info);assert(info.output_valid_mask==255&&info.input_valid_mask==15);
        assert(info.input_extended_mask==(v>=5?15:0)&&info.output_corrected_mask==(v==6?255:0));
        for(unsigned ch=0;ch<8;++ch){
            papaya_dac_curve_t curve;
            for(unsigned r=0;r<3;++r){
                assert(cal_prepare_curve(&d,&info,ch,(papaya_dac_range_t)r,&curve)==PAPAYA_OK);
                for(int target=-5000;target<=10000;++target){
                    assert(cal_output_code(&d,&info,ch,target,&code)==PAPAYA_OK);
                    assert(code==(v==6?ref_code(&d,ch,target):ref_base(d.output[ch],target)));
                    uint16_t cached=65535;
                    bool in=target>=(r==2?-5000:0)&&target<=(r==1?10000:5000);
                    assert(papaya_dac_curve_encode(&curve,target,&cached)==(in?PAPAYA_OK:PAPAYA_INVALID_ARGUMENT));
                    assert(cached==(in?code:65535));
                }
            }
        }
        assert(cal_decode(payload,n-1,&d)==PAPAYA_CALIBRATION_UNAVAILABLE);
        assert(!d.version&&!d.generation);
    }
    size_t n=make_payload(6);assert(cal_decode(payload,n,&d)==PAPAYA_OK);
    cal_validate(&d,&info);assert(cal_input_mv(&d,&info,0,2250,&mv)==PAPAYA_OK&&mv==0);
    assert(cal_input_mv(&d,&info,0,1400,&mv)==PAPAYA_OK&&mv==5000);
    assert(cal_input_mv(&d,&info,0,4095,&mv)==PAPAYA_OK&&mv==-10000);
    assert(cal_output_code(&d,&info,0,10001,&code)==PAPAYA_INVALID_ARGUMENT);
    d.delta[0][60]=1;cal_validate(&d,&info);assert(!(info.output_valid_mask&1));
    assert(cal_output_code(&d,&info,0,0,&code)==PAPAYA_CALIBRATION_UNAVAILABLE);
    d.input_q8[0][1]=d.input_q8[0][0];cal_validate(&d,&info);
    assert(!(info.input_valid_mask&1)&&!info.output_valid_mask);
    reset();assert(cal_read(read,0,&d)==PAPAYA_CALIBRATION_UNAVAILABLE);
    super(0,1,0,0,true);uint32_t off=record(0x10000,1,n,true,1,0,0x01000400);
    assert(cal_read(read,0,&d)==PAPAYA_OK&&d.generation==1);
    uint32_t next=off+record(0x10000+off,2,n,false,1,0,0x01000400);
    record(0x10000+next,3,n,true,1,0,0x01000400);
    assert(cal_read(read,0,&d)==PAPAYA_OK&&d.generation==3);
    nor[0x10000+next+36+10]^=1;assert(cal_read(read,0,&d)==PAPAYA_OK&&d.generation==1);
    record(0x10000+next,3,n,true,1,0,0x01000400);next+=1792;
    record(0x10000+next,4,0,true,5,1,0x01000400);assert(cal_read(read,0,&d)==PAPAYA_CALIBRATION_UNAVAILABLE);
    record(0x807000,9,n,true,1,0,0x01000400);super(0x1000,2,1,1792,false);
    assert(cal_read(read,0,&d)==PAPAYA_CALIBRATION_UNAVAILABLE);
    super(0x1000,2,1,1792,true);assert(cal_read(read,0,&d)==PAPAYA_OK&&d.generation==9);
    fail_at=0x807000;assert(cal_read(read,0,&d)==PAPAYA_IO_ERROR&&!d.version);
    reset();super(0,1,0,0,true);off=record(0x10000,UINT32_MAX,n,true,1,0,0x01000400);
    off+=record(0x10000+off,1,n,true,1,0,0x01000400);assert(cal_read(read,0,&d)==PAPAYA_OK&&d.generation==1);
    w16(payload+4,7);record(0x10000+off,2,n,true,1,0,0x01000400);
    assert(cal_read(read,0,&d)==PAPAYA_CALIBRATION_UNAVAILABLE&&!d.version);
    reset();n=make_payload(6);super(0,1,0,0,true);record(0x10000,1,n,true,1,0,0x01000400);
    if(argc==2){FILE*f=fopen(argv[1],"wb");assert(f);assert(fwrite(nor,1,sizeof nor,f)==sizeof nor);fclose(f);}
    return 0;
}
