#include "papaya/storage.h"
#include "papaya/preset_format.h"
#include "papaya/timer.h"
#include "spi1_private.h"
#include "dynamic_storage.h"
#include "storage_pool.h"
#include <string.h>
#define APP_BASE 0x08010000u
#define META 0x0805FF00u
_Static_assert(PAPAYA_STORAGE_POOL_BYTES==PS_MAX_POOL_BYTES,"pool geometry");
_Static_assert(PAPAYA_STORAGE_MAX_BYTES==PS_MAX_PAYLOAD&&PAPAYA_STORAGE_LABEL_BYTES==PS_LABEL_BYTES,"API geometry");
/* Only linked by apps using this optional API. No heap or resident background task. */
static ps_store_t store;
static bool opened;
static uint32_t u32(const uint8_t *p){return papaya_pmp2_u32(p);}
static bool foreground(void){uint32_t ipsr;__asm volatile("mrs %0,ipsr":"=r"(ipsr));return !ipsr;}
static bool idle(void){
    if(!foreground())return false;
    papaya_timer_stats_t stats;
    return papaya_timer_stats(&stats)==PAPAYA_OK&&!stats.running;
}
static bool identity(uint8_t uuid[16]){
    const uint8_t *m=(const uint8_t*)(uintptr_t)META,*p=m+32;
    uint32_t bytes=u32(m+16);
    if(u32(m)!=0x41504150u||u32(m+4)!=0x31465532u||u32(m+8)!=1||
       u32(m+12)!=APP_BASE||bytes<408||bytes>META-APP_BASE||u32(m+24)!=0xD37B5A11u||
       u32(m+28)!=0x8C4A70E1u||memcmp(p,"PAID",4)||papaya_pmp2_u16(p+4)!=2||
       papaya_pmp2_u16(p+6)!=128||u32(p+8)!=UINT32_MAX||u32(p+12)>1||u32(p+16)!=1||
       !papaya_pmp2_uuid(p+108)||~papaya_pmp2_crc_update(UINT32_MAX,m,156)!=u32(p+124))return false;
    for(unsigned i=160;i<256;i++)if(m[i]!=255)return false;
    /* Reject an old manifest left by a direct SWD upload. */
    if(~papaya_pmp2_crc_update(UINT32_MAX,(const uint8_t*)(uintptr_t)APP_BASE,bytes)!=u32(m+20))return false;
    memcpy(uuid,p+108,16);return true;
}
static papaya_storage_status_t map(ps_status_t r){
    switch(r){case PS_OK:return PAPAYA_STORAGE_OK;case PS_EMPTY:case PS_NOT_FOUND:return PAPAYA_STORAGE_NOT_FOUND;
    case PS_INVALID:return PAPAYA_STORAGE_INVALID;case PS_FULL:return PAPAYA_STORAGE_FULL;
    case PS_IO:return PAPAYA_STORAGE_IO;default:return PAPAYA_STORAGE_CORRUPT;}
}
static papaya_storage_status_t ready(void){
    if(!idle())return PAPAYA_STORAGE_BUSY;
    if(!opened||(!store.mounted&&!store.empty))return PAPAYA_STORAGE_UNAVAILABLE;
    return PAPAYA_STORAGE_OK;
}
papaya_storage_status_t papaya_storage_open(void){
    if(!idle()||opened)return PAPAYA_STORAGE_BUSY;
    if(!papaya_platform_ready())return PAPAYA_STORAGE_UNAVAILABLE;
    uint8_t uuid[16];if(!identity(uuid))return PAPAYA_STORAGE_UNAVAILABLE;
    papaya_status_t s=spi1_store_begin();
    if(s!=PAPAYA_OK)return s==PAPAYA_BUSY?PAPAYA_STORAGE_BUSY:PAPAYA_STORAGE_IO;
    ps_backend_t io={NULL,PAPAYA_STORAGE_POOL_BYTES,spi1_store_read,spi1_store_program,spi1_store_erase};
    ps_status_t r=ps_mount(&store,&io,uuid,1);
    if(r!=PS_OK&&r!=PS_EMPTY){spi1_store_end();return map(r);}
    opened=true;return PAPAYA_STORAGE_OK;
}
papaya_storage_status_t papaya_storage_close(void){
    if(!foreground())return PAPAYA_STORAGE_BUSY;
    if(!opened)return PAPAYA_STORAGE_UNAVAILABLE;
    spi1_store_end();opened=false;store.mounted=store.empty=false;return PAPAYA_STORAGE_OK;
}
static bool source(void *ctx,uint32_t off,void *out,size_t n){memcpy(out,(const uint8_t*)ctx+off,n);return true;}
static bool sink(void *ctx,uint32_t off,const void *p,size_t n){memcpy((uint8_t*)ctx+off,p,n);return true;}
papaya_storage_status_t papaya_storage_save(uint32_t key,uint32_t schema,const char *label,const void *data,size_t bytes){
    papaya_storage_status_t r=ready();if(r!=PAPAYA_STORAGE_OK)return r;
    if(!data||!bytes||bytes>PS_MAX_PAYLOAD||key==UINT32_MAX||!schema||schema==UINT32_MAX||!label)return PAPAYA_STORAGE_INVALID;
    ps_info_t info={.key=key,.schema=schema,.hardware=1,.length=(uint32_t)bytes};
    unsigned i=0;for(;i<PS_LABEL_BYTES&&label[i];i++)info.label[i]=label[i];
    if(i==PS_LABEL_BYTES||!papaya_pmp2_label((const uint8_t*)info.label))return PAPAYA_STORAGE_INVALID;
    info.crc=~papaya_pmp2_crc_update(UINT32_MAX,data,bytes);
    if(store.empty){ps_status_t s=ps_init(&store);if(s!=PS_OK)return map(s);}
    return map(ps_save(&store,&info,source,(void*)data));
}
static void copy(papaya_storage_info_t *out,const ps_info_t *info){
    out->key=info->key;out->schema=info->schema;out->length=info->length;memcpy(out->label,info->label,PS_LABEL_BYTES);
}
papaya_storage_status_t papaya_storage_load(uint32_t key,void *data,size_t capacity,papaya_storage_info_t *out){
    papaya_storage_status_t r=ready();if(r!=PAPAYA_STORAGE_OK)return r;
    if(!data||!out)return PAPAYA_STORAGE_INVALID;
    if(store.empty)return PAPAYA_STORAGE_NOT_FOUND;
    ps_info_t info;ps_status_t s=ps_info(&store,key,&info);if(s!=PS_OK)return map(s);
    if(capacity<info.length)return PAPAYA_STORAGE_TOO_SMALL;
    s=ps_load(&store,key,sink,data);if(s==PS_OK)copy(out,&info);return map(s);
}
papaya_storage_status_t papaya_storage_info(uint32_t key,papaya_storage_info_t *out){
    papaya_storage_status_t r=ready();if(r!=PAPAYA_STORAGE_OK)return r;
    if(!out)return PAPAYA_STORAGE_INVALID;
    if(store.empty)return PAPAYA_STORAGE_NOT_FOUND;
    ps_info_t info;ps_status_t s=ps_info(&store,key,&info);if(s==PS_OK)copy(out,&info);return map(s);
}
papaya_storage_status_t papaya_storage_list(uint16_t ordinal,papaya_storage_info_t *out){
    papaya_storage_status_t r=ready();if(r!=PAPAYA_STORAGE_OK)return r;
    if(!out)return PAPAYA_STORAGE_INVALID;
    if(store.empty)return PAPAYA_STORAGE_NOT_FOUND;
    ps_info_t info;ps_status_t s=ps_list(&store,ordinal,&info);if(s==PS_OK)copy(out,&info);return map(s);
}
papaya_storage_status_t papaya_storage_delete(uint32_t key){
    papaya_storage_status_t r=ready();if(r!=PAPAYA_STORAGE_OK)return r;
    return store.empty?PAPAYA_STORAGE_NOT_FOUND:map(ps_delete(&store,key));
}
papaya_storage_status_t papaya_storage_space(uint16_t *free_sectors,uint16_t *largest){
    papaya_storage_status_t r=ready();if(r!=PAPAYA_STORAGE_OK)return r;
    if(!free_sectors||!largest)return PAPAYA_STORAGE_INVALID;
    if(store.empty){*free_sectors=*largest=PS_MAX_DATA_SECTORS;return PAPAYA_STORAGE_OK;}
    return map(ps_space(&store,free_sectors,largest));
}
