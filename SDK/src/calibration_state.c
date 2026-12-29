#include "calibration_state.h"
#define PAGE 256u
#define JOURNAL 0x100000u
#define RECORD_BYTES 1612u
static uint16_t u16(const uint8_t *p){return (uint16_t)(p[0]|((uint16_t)p[1]<<8));}
static uint32_t u32(const uint8_t *p){return (uint32_t)u16(p)|((uint32_t)u16(p+2)<<16);}
static void clear_data(cal_data_t *d){volatile uint8_t *p=(volatile uint8_t*)d;for(size_t n=0;n<sizeof(*d);++n)p[n]=0;}
static uint32_t update_crc(uint32_t crc,const uint8_t *p,size_t n)
{
    while(n--){crc^=*p++;for(unsigned b=0;b<8;++b)crc=(crc>>1)^((crc&1u)?0xEDB88320u:0u);}
    return crc;
}
static uint32_t crc32(const uint8_t *p,size_t n){return ~update_crc(UINT32_MAX,p,n);}
static bool erased(const uint8_t *p,size_t n){while(n--)if(*p++!=255u)return false;return true;}
static bool newer(uint32_t a,uint32_t b){uint32_t d=a-b;return d&&d<0x80000000u;}
static bool super_valid(const uint8_t *p)
{
    return u32(p)==0x504D5342u&&u16(p+4)==1&&u16(p+6)==80&&u32(p+8)&&
        u32(p+12)==0x1000000u&&u32(p+16)==0&&u32(p+20)==0x10000u&&
        u32(p+24)==0x10000u&&u32(p+28)==0x7F7000u&&u32(p+32)==0x807000u&&u32(p+36)==0x7F7000u&&
        u32(p+40)==0xFFE000u&&u32(p+44)==0x1000u&&u32(p+48)==0xFFF000u&&u32(p+52)==0x1000u&&
        u32(p+56)<=JOURNAL&&u32(p+60)<=JOURNAL&&!(u32(p+56)%PAGE)&&!(u32(p+60)%PAGE)&&
        u32(p+64)&&p[68]<=1&&u32(p+72)==crc32(p,72)&&u32(p+76)==0x504D5343u;
}
static bool header_valid(const uint8_t *p)
{
    uint16_t type=u16(p+8),flags=u16(p+10);uint32_t bytes=u32(p+20);
    return u32(p)==0x504D4F42u&&u16(p+4)==1&&u16(p+6)==36&&u32(p+16)&&bytes<=JOURNAL-36u&&
        ((type>=1&&type<=4)||type==6||(type==5&&!bytes&&flags>=1&&flags<=4))&&u32(p+28)==crc32(p,28);
}
papaya_status_t cal_decode(const uint8_t *p,size_t n,cal_data_t *d)
{
    clear_data(d);
    if(!p||n<8||u32(p)!=0x504D5332u||u16(p+6)!=n)return PAPAYA_CALIBRATION_UNAVAILABLE;
    uint16_t v=u16(p+4);
    if(v<2||v>6)return PAPAYA_CALIBRATION_UNAVAILABLE;
    size_t expected=v==2?90:v<=4?92:v==5?160:RECORD_BYTES;
    if(n!=expected||(v>=5&&(u32(p+156)&~15u))||(v>=6&&(u32(p+1608)&~255u)))return PAPAYA_CALIBRATION_UNAVAILABLE;
    for(unsigned c=0;c<8;++c)for(unsigned a=0;a<4;++a)d->output[c][a]=u16(p+10+(c*4+a)*2);
    for(unsigned c=0;c<4;++c)for(unsigned a=0;a<2;++a)d->input[c][a]=u16(p+74+(c*2+a)*2);
    if(v>=5){
        for(unsigned c=0;c<4;++c)for(unsigned a=0;a<4;++a)d->input_q8[c][a]=u32(p+92+(c*4+a)*4);
        d->input_mask=u32(p+156);
    }
    if(v>=6){
        for(unsigned c=0;c<8;++c)for(unsigned a=0;a<181;++a){
            uint8_t x=p[160+c*181+a];d->delta[c][a]=(int8_t)(x<128?x:(int)x-256);
        }
        d->nonlinear_mask=u32(p+1608);
    }
    d->version=v;return PAPAYA_OK;
}
papaya_status_t cal_read(cal_read_fn read,void *ctx,cal_data_t *d)
{
    clear_data(d);
    uint8_t a[80],b[80],page[PAGE];
    if(!read||!read(ctx,0,a,sizeof a)||!read(ctx,0x1000,b,sizeof b))return PAPAYA_IO_ERROR;
    bool va=super_valid(a),vb=super_valid(b);
    if(!va&&!vb)return PAPAYA_CALIBRATION_UNAVAILABLE;
    const uint8_t *sb=vb&&(!va||newer(u32(b+8),u32(a+8)))?b:a;
    uint32_t base=sb[68]?0x807000u:0x10000u,tail=u32(sb+(sb[68]?60:56));
    uint32_t best_gen=0,best_addr=0,best_n=0,best_crc=0;
    bool deleted=false;
    for(uint32_t off=0;off<JOURNAL;){
        if(!read(ctx,base+off,page,sizeof page))return PAPAYA_IO_ERROR;
        if(erased(page,sizeof page)){if(off>=tail)break;off+=PAGE;continue;}
        if(!header_valid(page)){off+=PAGE;continue;}
        uint32_t n=u32(page+20),gen=u32(page+16),id=u32(page+12),span=(n+36u+PAGE-1u)&~(PAGE-1u);
        if(span>JOURNAL-off)break;
        uint16_t type=u16(page+8);bool tomb=type==5&&u16(page+10)==1;
        uint32_t crc=u32(page+24);
        if(id==0x01000400u&&(type==1||tomb)&&u32(page+32)==0x504D434Du&&
           (!best_gen||newer(gen,best_gen)||gen==best_gen)){
            uint32_t calc=UINT32_MAX;
            for(uint32_t pos=0;pos<n;){
                size_t chunk=n-pos>PAGE?PAGE:n-pos;
                if(!read(ctx,base+off+36u+pos,page,chunk))return PAPAYA_IO_ERROR;
                calc=update_crc(calc,page,chunk);pos+=(uint32_t)chunk;
            }
            if(~calc==crc){best_gen=gen;best_addr=base+off+36u;best_n=n;best_crc=crc;deleted=tomb;}
        }
        off+=span;
    }
    if(!best_gen||deleted||best_n<8||best_n>RECORD_BYTES)return PAPAYA_CALIBRATION_UNAVAILABLE;
    uint8_t payload[RECORD_BYTES];
    if(!read(ctx,best_addr,payload,best_n))return PAPAYA_IO_ERROR;
    if(crc32(payload,best_n)!=best_crc)return PAPAYA_CALIBRATION_UNAVAILABLE;
    papaya_status_t r=cal_decode(payload,best_n,d);
    if(r==PAPAYA_OK)d->generation=best_gen;
    return r;
}
static bool ordered_output(const uint16_t *a)
{return a[0]<=4095&&a[0]>a[1]&&a[1]>a[2]&&a[2]>a[3];}
static bool ordered_input(const uint16_t *a)
{return a[0]<=4095&&a[0]>a[1]&&(unsigned)(a[0]-a[1])>=1500u;}
static bool ordered_q8(const uint32_t *a)
{
    if(a[0]>4095u*256u)return false;
    for(unsigned i=0;i<3;++i)if(a[i]<=a[i+1]||a[i]-a[i+1]<400u*256u)return false;
    return true;
}
static uint16_t base_code(const uint16_t *a,int32_t mv)
{
    unsigned i=mv<=0?0:mv<=5000?1:2;
    int32_t start=-5000+(int32_t)i*5000;
    uint32_t delta=(uint32_t)(a[i]-a[i+1]),dist=(uint32_t)(mv-start);
    return (uint16_t)(a[i]-(delta*dist+2500u)/5000u);
}
static int32_t pitch_mv(unsigned index)
{
    int32_t semitone=(int32_t)index-60;
    int32_t positive=((semitone<0?-semitone:semitone)*1000+6)/12;
    return semitone<0?-positive:positive;
}
static int32_t corrected(const cal_data_t *d,unsigned ch,unsigned i)
{return (int32_t)base_code(d->output[ch],pitch_mv(i))+d->delta[ch][i];}
void cal_validate(const cal_data_t *d,papaya_calibration_info_t *info)
{
    info->output_valid_mask=info->input_valid_mask=info->output_corrected_mask=info->input_extended_mask=0;
    if(d->version<2||d->version>6)return;
    for(unsigned ch=0;ch<4;++ch){
        if(d->input_mask&(1u<<ch)){
            if(!ordered_q8(d->input_q8[ch]))continue;
            info->input_extended_mask|=1u<<ch;
        }else if(!ordered_input(d->input[ch]))continue;
        info->input_valid_mask|=1u<<ch;
    }
    for(unsigned ch=0;ch<8;++ch){
        if(!ordered_output(d->output[ch]))continue;
        if(d->nonlinear_mask&(1u<<ch)){
            if(!(info->input_extended_mask&1u))continue;
            int32_t prev=4096;
            bool valid=true;
            for(unsigned i=0;i<181;++i){
                int32_t code=corrected(d,ch,i);
                if(d->delta[ch][i]==-128||(i%60u==0&&d->delta[ch][i])||code<0||code>=prev){valid=false;break;}
                prev=code;
            }
            if(!valid)continue;
            info->output_corrected_mask|=1u<<ch;
        }
        info->output_valid_mask|=1u<<ch;
    }
}
static inline uint32_t nonlinear_position(int32_t mv,uint32_t *fraction)
{
    uint32_t t=(uint32_t)(mv+5000)*12u;
    *fraction=((t%1000u)*1048576u+500u)/1000u;
    return t/1000u;
}
static inline uint16_t nonlinear_interp(uint32_t a,uint32_t b,uint32_t f)
{return (uint16_t)(a-(((a-b)*f+0x7FFFFu)>>20));}
papaya_status_t cal_output_code(const cal_data_t *d,const papaya_calibration_info_t *info,uint8_t ch,int32_t mv,uint16_t *code)
{
    if(!code||ch>=8||mv< -5000||mv>10000)return PAPAYA_INVALID_ARGUMENT;
    if(!(info->output_valid_mask&(1u<<ch)))return PAPAYA_CALIBRATION_UNAVAILABLE;
    if(info->output_corrected_mask&(1u<<ch)){
        uint32_t f,i=nonlinear_position(mv,&f);
        uint32_t a=(uint32_t)corrected(d,ch,i);
        if(i==180){*code=(uint16_t)a;return PAPAYA_OK;}
        *code=nonlinear_interp(a,(uint32_t)corrected(d,ch,i+1),f);
    }else *code=base_code(d->output[ch],mv);
    return PAPAYA_OK;
}
papaya_status_t cal_prepare_curve(const cal_data_t *d,const papaya_calibration_info_t *info,uint8_t ch,
                                  papaya_dac_range_t range,papaya_dac_curve_t *curve)
{
    if(!curve||ch>=8)return PAPAYA_INVALID_ARGUMENT;
    if(!(info->output_valid_mask&(1u<<ch)))return PAPAYA_CALIBRATION_UNAVAILABLE;
    curve->range=range;
    curve->nonlinear=(info->output_corrected_mask&(1u<<ch))!=0;
    for(unsigned i=0;i<(curve->nonlinear?181u:4u);++i)
        curve->codes[i]=curve->nonlinear?(uint16_t)corrected(d,ch,i):d->output[ch][i];
    return PAPAYA_OK;
}
papaya_status_t papaya_dac_curve_encode(const papaya_dac_curve_t *curve,int32_t mv,uint16_t *code)
{
    if(!curve||!code)return PAPAYA_INVALID_ARGUMENT;
    int32_t min,max;
    switch(curve->range){
        case PAPAYA_DAC_0_5V:min=0;max=5000;break;
        case PAPAYA_DAC_0_10V:min=0;max=10000;break;
        case PAPAYA_DAC_BIPOLAR_5V:min=-5000;max=5000;break;
        default:return PAPAYA_INVALID_ARGUMENT;
    }
    if(mv<min||mv>max)return PAPAYA_INVALID_ARGUMENT;
    if(curve->nonlinear){
        uint32_t f,i=nonlinear_position(mv,&f);
        uint32_t a=curve->codes[i];
        if(i==180){*code=(uint16_t)a;return PAPAYA_OK;}
        *code=nonlinear_interp(a,curve->codes[i+1],f);
    }else *code=base_code(curve->codes,mv);
    return PAPAYA_OK;
}
papaya_status_t cal_input_mv(const cal_data_t *d,const papaya_calibration_info_t *info,uint8_t ch,uint16_t raw,int32_t *mv)
{
    if(!mv||ch>=4||raw>4095)return PAPAYA_INVALID_ARGUMENT;
    if(!(info->input_valid_mask&(1u<<ch)))return PAPAYA_CALIBRATION_UNAVAILABLE;
    int32_t value;
    if(info->input_extended_mask&(1u<<ch)){
        uint32_t q=(uint32_t)raw<<8;const uint32_t *a=d->input_q8[ch];
        unsigned i=q>=a[1]?0:q<=a[2]?2:1;
        int64_t n=((int64_t)a[i]-q)*5000,den=a[i]-a[i+1];
        value=-5000+(int32_t)i*5000+(int32_t)(n>=0?(n+den/2)/den:-((-n+den/2)/den));
    }else{
        const uint16_t *a=d->input[ch];int32_t den=a[0]-a[1],n=((int32_t)a[0]-raw)*20000;
        value=-10000+(n>=0?(n+den/2)/den:-((-n+den/2)/den));
    }
    if(value< -10000)value=-10000;
    if(value>10000)value=10000;
    *mv=value;return PAPAYA_OK;
}
