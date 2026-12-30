/* Private engine verification: NOR model with page/sector and 1->0 checks. */
#include "dynamic_storage.h"
#include "papaya/preset_format.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define SMALL (14u*PS_SECTOR)
#define GUARD 16u
#define BANK (PS_BANK_SECTORS*PS_SECTOR)
#define ENTRY(i) (PS_PAGE+64u*(i))
#define MAX_ENTRIES ((BANK-PS_PAGE)/64u)
static uint8_t memory[PS_MAX_POOL_BYTES+2*GUARD],baseline[PS_MAX_POOL_BYTES+2*GUARD];
static uint8_t payload[PS_MAX_PAYLOAD],received[PS_MAX_PAYLOAD],other_payload[PS_MAX_PAYLOAD];
static ps_store_t st;
static const uint8_t A[16]={1,2,3,4,5,6,0x41,8,0x89,10,11,12,13,14,15,16};
static const uint8_t B[16]={2,2,3,4,5,6,0x41,8,0x89,10,11,12,13,14,15,16};
static uint32_t size;
static unsigned ops,cut,pattern,cases;
static bool dead;
static uint8_t *flash(void){return memory+GUARD;}
static uint32_t crc(const uint8_t *p,size_t n){return ~papaya_pmp2_crc_update(UINT32_MAX,p,n);}
static void put32(uint8_t *p,uint32_t n){for(unsigned i=0;i<4;i++)p[i]=(uint8_t)(n>>(i*8));}
static bool read_nor(void *ctx,uint32_t a,void *p,size_t n){
    (void)ctx;assert(a<=size&&n<=size-a);if(dead)return false;
    memcpy(p,flash()+a,n);return true;
}
static size_t mutate_count(size_t n){
    ++ops;if(ops!=cut)return n;
    dead=true;
    switch(pattern){case 0:return 0;case 1:return 1;case 2:return n/2;
    case 3:return n-1;case 4:return n;case 5:return n;case 6:return n;default:return n;}
}
static bool program_nor(void *ctx,uint32_t a,const void *p,size_t n){
    (void)ctx;assert(n&&a<=size&&n<=size-a&&n<=PS_PAGE-(a%PS_PAGE));if(dead)return false;
    const uint8_t *src=p;size_t k=mutate_count(n);
    for(size_t i=0;i<n;i++)assert((flash()[a+i]&src[i])==src[i]);
    for(size_t i=0;i<k;i++){
        uint8_t mask=dead&&pattern==5?(uint8_t)(0x55u^(i&1u?0xffu:0u)):0;
        if(dead&&pattern==6&&i%3u)continue;
        flash()[a+i]&=src[i]|mask;
    }return !dead;
}
static bool erase_nor(void *ctx,uint32_t a){
    (void)ctx;assert(a%PS_SECTOR==0&&a<=size&&PS_SECTOR<=size-a);if(dead)return false;
    size_t k=mutate_count(PS_SECTOR);
    for(size_t i=0;i<k;i++){
        if(dead&&pattern==5)flash()[a+i]|=(uint8_t)(0x55u^(i&1u?0xffu:0u));
        else if(!dead||pattern!=6||i%3u==0)flash()[a+i]=255;
    }return !dead;
}
static void guard(void){
    for(unsigned i=0;i<GUARD;i++){assert(memory[i]==0x36);assert(flash()[size+i]==0x36);}
}
static void reset(uint32_t bytes){
    size=bytes;memset(memory,0x36,sizeof memory);memset(flash(),255,size);
    dead=false;cut=ops=0;
}
static ps_status_t mount(const uint8_t *id,uint32_t hw,bool writable){
    ps_backend_t io={NULL,size,read_nor,writable?program_nor:NULL,writable?erase_nor:NULL};
    return ps_mount(&st,&io,id,hw);
}
static void open(const uint8_t *id){assert(mount(id,1,true)==PS_OK);}
static void init(uint32_t bytes){
    reset(bytes);assert(mount(A,1,true)==PS_EMPTY);assert(ops==0);assert(ps_init(&st)==PS_OK);
}
static bool source(void *ctx,uint32_t off,void *p,size_t n){memcpy(p,(const uint8_t*)ctx+off,n);return true;}
static bool sink(void *ctx,uint32_t off,const void *p,size_t n){memcpy((uint8_t*)ctx+off,p,n);return true;}
static bool no_source(void *ctx,uint32_t off,void *p,size_t n){(void)ctx;(void)off;(void)p;(void)n;return false;}
static ps_info_t info(uint32_t key,uint32_t len,const uint8_t *data){
    ps_info_t i={.key=key,.schema=1,.hardware=st.hardware,.length=len,.crc=crc(data,len),.label="Test preset"};return i;
}
static ps_status_t save(uint32_t key,uint32_t len,const uint8_t *data){
    ps_info_t i=info(key,len,data);return ps_save(&st,&i,source,(void*)data);
}
static void equal(uint32_t key,uint32_t len,const uint8_t *data){
    ps_info_t i;assert(ps_info(&st,key,&i)==PS_OK&&i.length==len&&i.crc==crc(data,len));
    memset(received,0,sizeof received);assert(ps_load(&st,key,sink,received)==PS_OK&&!memcmp(received,data,len));
}
static void snapshot(void){memcpy(baseline,memory,size+2*GUARD);}
static void restore(void){memcpy(memory,baseline,size+2*GUARD);dead=false;cut=ops=0;}
/* Each operation is cut at every mutating primitive and seven tear patterns.
   A severely ambiguous metadata failure is permitted only if no subsequent
   mutation can occur without remount and positive directory validation. */
enum op_kind {INIT,INSERT,REPLACE,DELETE};
static ps_status_t perform(enum op_kind kind){
    if(kind==INIT)return ps_init(&st);
    if(kind==DELETE)return ps_delete(&st,7);
    return save(kind==INSERT?9:7,1200,other_payload);
}
static void interrupted(enum op_kind kind,bool allow_ambiguous){
    snapshot();ops=0;assert(perform(kind)==PS_OK);unsigned count=ops;
    unsigned ambiguous=0;
    for(unsigned i=1;i<=count;i++)for(pattern=0;pattern<7;pattern++){
        restore();assert(mount(A,1,true)==(kind==INIT?PS_EMPTY:PS_OK));
        cut=i;(void)perform(kind);assert(dead);dead=false;cut=0;unsigned before=ops;
        ps_status_t r=mount(A,1,true);assert(ops==before);
        if(r==PS_CORRUPT&&allow_ambiguous){
            ++ambiguous;assert(save(1,1,payload)==PS_INVALID&&ps_init(&st)==PS_INVALID&&ops==before);
        }else if(kind==INIT){
            assert(r==PS_EMPTY||r==PS_OK);
            if(r==PS_EMPTY)assert(ps_init(&st)==PS_OK);
            assert(st.count==0);
        }else{
            if(r!=PS_OK){fprintf(stderr,"mount=%d kind=%d cut=%u/%u pattern=%u\n",r,kind,i,count,pattern);assert(0);}
            ps_info_t inf;ps_status_t prior=ps_info(&st,7,&inf);
            if(kind==DELETE){if(prior==PS_OK)equal(7,1000,payload);else assert(prior==PS_NOT_FOUND);}
            else if(kind==REPLACE){assert(prior==PS_OK);if(inf.length==1000)equal(7,1000,payload);else equal(7,1200,other_payload);}
            else {equal(7,1000,payload);ps_status_t inserted=ps_info(&st,9,&inf);
                if(inserted==PS_OK)equal(9,1200,other_payload);else assert(inserted==PS_NOT_FOUND);}
            open(B);equal(7,300,payload);open(A);
            /* A successful next mutation must reclaim any orphan safely. */
            assert(save(10,30,payload)==PS_OK);equal(10,30,payload);
            open(B);equal(7,300,payload);
        }
        guard();++cases;
    }
    printf("operation %d: %u cuts (%u fail-closed)\n",kind,count*7,ambiguous);
    restore();assert(mount(A,1,true)==(kind==INIT?PS_EMPTY:PS_OK));
}
static void pair(void){init(SMALL);assert(save(7,1000,payload)==PS_OK);open(B);assert(save(7,300,payload)==PS_OK);open(A);}
static void fill_journal(void){
    while(st.next<MAX_ENTRIES)assert(save(7,1000,payload)==PS_OK);
}
int main(void){
    for(unsigned i=0;i<sizeof payload;i++){payload[i]=(uint8_t)(i*17+3);other_payload[i]=(uint8_t)(i*19+41);}
    reset(SMALL);assert(mount(A,1,true)==PS_EMPTY);interrupted(INIT,false);
    reset(SMALL);flash()[size-1]=0;assert(mount(A,1,true)==PS_CORRUPT);
    assert(ps_init(&st)==PS_INVALID&&ops==0);
    pair();interrupted(INSERT,false);interrupted(REPLACE,false);interrupted(DELETE,false);
    pair();fill_journal();interrupted(REPLACE,false);
    assert(save(7,1000,payload)==PS_OK);assert(st.epoch==2);fill_journal();
    interrupted(REPLACE,true);
    pair();unsigned writes=ops;assert(mount(A,2,true)==PS_OK);
    assert(save(7,1,payload)==PS_INVALID&&ops==writes);
    ps_info_t i;assert(ps_info(&st,7,&i)==PS_INVALID);
    assert(mount(A,1,false)==PS_OK);equal(7,1000,payload);assert(save(8,1,payload)==PS_INVALID&&ops==writes);
    open(A);i=info(9,17,payload);assert(ps_save(&st,&i,no_source,NULL)==PS_IO);
    open(A);assert(ps_info(&st,9,&i)==PS_NOT_FOUND);equal(7,1000,payload);
    i=info(9,17,payload);i.crc^=1;assert(ps_save(&st,&i,source,payload)==PS_CORRUPT);
    open(A);assert(ps_info(&st,9,&i)==PS_NOT_FOUND);
    /* Corrupt committed payload: no sink data emitted. */
    unsigned sector=st.live[0].first;flash()[2*BANK+sector*PS_SECTOR+PS_PAGE]^=1;
    memset(received,0x77,sizeof received);assert(ps_load(&st,7,sink,received)==PS_CORRUPT&&received[0]==0x77);
    open(B);equal(7,300,payload);
    pair();fill_journal();assert(save(7,1000,payload)==PS_OK);assert(st.epoch==2);
    flash()[BANK+ENTRY(st.next-1)+56]^=1;assert(mount(A,1,true)==PS_CORRUPT);
    /* A forged CRC-valid but overlapping journal entry is not accepted,
       including historical overlap hidden by a subsequent replacement. */
    pair();assert(save(9,5,payload)==PS_OK);uint8_t *e=flash()+ENTRY(1);
    e[24]=0;e[25]=0;put32(e+56,crc(e,56));assert(mount(A,1,true)==PS_CORRUPT);
    /* Fragmentation: two free isolated sectors are insufficient for a
       two-sector record. Nothing is silently moved or discarded. */
    init(SMALL);
    for(unsigned n=0;n<6;n++)assert(save(n,1,payload)==PS_OK);
    assert(ps_delete(&st,1)==PS_OK&&ps_delete(&st,3)==PS_OK);
    uint16_t f,l;assert(ps_space(&st,&f,&l)==PS_OK&&f==2&&l==1);
    writes=ops;assert(save(22,4096,payload)==PS_FULL&&ops==writes);
    assert(ps_delete(&st,2)==PS_OK);assert(save(22,4096,payload)==PS_OK);equal(22,4096,payload);
    init(PS_MAX_POOL_BYTES);
    assert(save(9,PS_MAX_PAYLOAD,payload)==PS_OK);equal(9,PS_MAX_PAYLOAD,payload);
    assert(ps_delete(&st,9)==PS_OK);
    for(unsigned n=0;n<PS_MAX_DATA_SECTORS;n++){
        open(n%2?A:B);assert(save(n/2,1,payload)==PS_OK);
    }
    uint16_t free_n,largest;assert(ps_space(&st,&free_n,&largest)==PS_OK&&!free_n&&!largest);
    writes=ops;assert(save(999,1,payload)==PS_FULL&&ops==writes);
    assert(save(0,1,payload)==PS_FULL&&ops==writes);
    /* Free a neighboring application's extent only via that app's owner. */
    open(B);assert(ps_delete(&st,0)==PS_OK);
    open(A);assert(save(0,1,other_payload)==PS_OK);equal(0,1,other_payload);
    open(B);assert(ps_info(&st,0,&i)==PS_NOT_FOUND);
    for(unsigned n=1;n<(PS_MAX_DATA_SECTORS+1)/2;n++)equal(n,1,payload);
    open(A);assert(ps_list(&st,0,&i)==PS_OK&&i.key==0);assert(ps_list(&st,111,&i)==PS_NOT_FOUND);
    /* Force compaction at almost-full occupancy, including a 223-entry
       directory snapshot and repeated bank reuse without losing other keys. */
    open(B);assert(save(0,1,payload)==PS_OK);
    for(unsigned n=0;n<35;n++){
        assert(ps_delete(&st,0)==PS_OK);assert(save(0,1,payload)==PS_OK);
    }
    assert(st.epoch>=3&&st.count==PS_MAX_DATA_SECTORS);
    for(unsigned n=0;n<(PS_MAX_DATA_SECTORS+1)/2;n++)equal(n,1,payload);
    open(A);equal(0,1,other_payload);
    for(unsigned n=1;n<PS_MAX_DATA_SECTORS/2;n++)equal(n,1,payload);
    guard();printf("PASS: %u interrupted transactions; UUID isolation, full pool, max record, corruption, read-only, hardware mismatch\n",cases);
    return 0;
}
