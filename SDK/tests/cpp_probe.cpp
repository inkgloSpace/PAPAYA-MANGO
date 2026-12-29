#include <stdint.h>
#include <stddef.h>
extern "C" {
volatile uint32_t cpp_data=0x12345678u;
volatile uint32_t cpp_stage,cpp_count,cpp_result;
void *memcpy(void *,const void *,size_t);
void *memmove(void *,const void *,size_t);
void *memset(void *,int,size_t);
int memcmp(const void *,const void *,size_t);
}
class Global {
public:
    Global(){cpp_stage=(cpp_data==0x12345678u&&cpp_stage==0)?1u:99u;}
    ~Global(){cpp_stage=cpp_result==0xC0DEu&&cpp_stage==3u?4u:99u;}
};
static Global global;
class Once {
public:
    Once(){++cpp_count;}
    ~Once(){cpp_stage=cpp_stage==2u?3u:99u;}
    unsigned value()const{return 7;}
};
static unsigned once()
{
    static Once object;
    return object.value();
}
extern "C" int main(void)
{
    unsigned a=once(),b=once();
    uint8_t src[8]={1,2,3,4,5,6,7,8},dst[8];
    memcpy(dst,src,sizeof(src));
    bool ok=memcmp(dst,src,sizeof(src))==0;
    memmove(dst+2,dst,6);
    ok=ok&&dst[2]==1&&dst[7]==6;
    memset(dst,0xA5,8);
    for(auto v:dst)ok=ok&&v==0xA5;
    if(cpp_stage==1&&cpp_count==1&&a+b==14&&ok){
        cpp_stage=2;cpp_result=0xC0DEu;
    }
    return 0;
}
