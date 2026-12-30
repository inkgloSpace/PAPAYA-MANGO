#include "dynamic_storage.h"
#include "papaya/preset_format.h"
#include <string.h>

#define BANK_BYTES (PS_BANK_SECTORS*PS_SECTOR)
#define DATA_BASE (2u*BANK_BYTES)
#define ENTRY_BYTES 64u
#define ENTRIES ((BANK_BYTES-PS_PAGE)/ENTRY_BYTES)
#define COMMIT 60u
#define RETIRE 64u
#define PREPARE 68u
#define NO_INDEX UINT16_MAX

typedef struct {
    uint8_t raw[PS_PAGE];
    uint32_t epoch,snapshot,snapshot_crc;
    bool blank,valid,retired,prepared;
} bank_t;

static uint16_t u16(const uint8_t *p){return papaya_pmp2_u16(p);}
static uint32_t u32(const uint8_t *p){return papaya_pmp2_u32(p);}
static void w16(uint8_t *p,uint16_t v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static void w32(uint8_t *p,uint32_t v){w16(p,(uint16_t)v);w16(p+2,(uint16_t)(v>>16));}
static uint32_t crc(const uint8_t *p,size_t n){return ~papaya_pmp2_crc_update(UINT32_MAX,p,n);}
static bool fill(const uint8_t *p,size_t n,uint8_t v){while(n--)if(*p++!=v)return false;return true;}
static bool bounds(const ps_store_t *s,uint32_t a,size_t n){return n&&a<s->io.bytes&&n<=s->io.bytes-a;}
static bool rd(const ps_store_t *s,uint32_t a,void *p,size_t n){return p&&bounds(s,a,n)&&s->io.read(s->io.ctx,a,p,n);}
static bool wr(const ps_store_t *s,uint32_t a,const void *p,size_t n){
    return s->io.program&&p&&bounds(s,a,n)&&n<=PS_PAGE-(a&(PS_PAGE-1))&&s->io.program(s->io.ctx,a,p,n);
}
static uint32_t bank_addr(unsigned bank){return bank*BANK_BYTES;}
static uint32_t entry_addr(unsigned bank,unsigned entry){return bank_addr(bank)+PS_PAGE+entry*ENTRY_BYTES;}
static uint32_t data_addr(unsigned sector){return DATA_BASE+sector*PS_SECTOR;}
static ps_status_t blank_range(const ps_store_t *s,uint32_t a,uint32_t n){
    uint8_t b[PS_PAGE];
    while(n){size_t k=n>sizeof b?sizeof b:n;if(!rd(s,a,b,k))return PS_IO;
        if(!fill(b,k,255))return PS_CORRUPT;
        a+=(uint32_t)k;n-=(uint32_t)k;}
    return PS_OK;
}
static bool checked_write(const ps_store_t *s,uint32_t a,const uint8_t *p,size_t n){
    uint8_t verify[PS_PAGE];
    return wr(s,a,p,n)&&rd(s,a,verify,n)&&!memcmp(verify,p,n);
}
static bool zero_word(const ps_store_t *s,uint32_t a){
    const uint8_t zero[4]={0};
    return checked_write(s,a,zero,sizeof zero);
}
static bool erase_sector(const ps_store_t *s,uint32_t a){
    return s->io.erase&&!(a&(PS_SECTOR-1))&&bounds(s,a,PS_SECTOR)&&
        s->io.erase(s->io.ctx,a)&&blank_range(s,a,PS_SECTOR)==PS_OK;
}
static void bank_header(const ps_store_t *s,uint8_t p[PS_PAGE],uint32_t epoch,uint32_t snapshot,uint32_t snapshot_crc){
    memset(p,255,PS_PAGE);memset(p,0,60);
    memcpy(p,"PSB2",4);w16(p+4,2);w16(p+6,PS_PAGE);w32(p+8,epoch);
    w32(p+12,snapshot);w32(p+16,snapshot_crc);w32(p+20,s->io.bytes);
    w32(p+56,crc(p,56));
}
static ps_status_t bank_read(const ps_store_t *s,unsigned bank,bank_t *b){
    if(!rd(s,bank_addr(bank),b->raw,PS_PAGE))return PS_IO;
    const uint8_t *p=b->raw;b->blank=fill(p,PS_PAGE,255);
    b->epoch=u32(p+8);b->snapshot=u32(p+12);b->snapshot_crc=u32(p+16);
    b->retired=u32(p+RETIRE)!=UINT32_MAX;b->prepared=u32(p+PREPARE)!=UINT32_MAX;
    b->valid=!memcmp(p,"PSB2",4)&&u16(p+4)==2&&u16(p+6)==PS_PAGE&&
        b->snapshot<=s->data_sectors&&u32(p+20)==s->io.bytes&&
        fill(p+24,32,0)&&u32(p+56)==crc(p,56)&&u32(p+COMMIT)==0&&
        fill(p+72,PS_PAGE-72,255);
    return PS_OK;
}
static uint16_t find(const ps_store_t *s,const uint8_t uuid[16],uint32_t key){
    for(uint16_t i=0;i<s->count;i++)if(s->live[i].key==key&&!memcmp(s->live[i].uuid,uuid,16))return i;
    return NO_INDEX;
}
static unsigned required_sectors(uint32_t bytes){return (bytes+PS_PAGE+PS_SECTOR-1)/PS_SECTOR;}
static bool entry_valid(const ps_store_t *s,const uint8_t p[ENTRY_BYTES]){
    if(memcmp(p,"PSE2",4)||!papaya_pmp2_uuid(p+4)||u32(p+20)==UINT32_MAX||
       u32(p+COMMIT)!=0||u32(p+56)!=crc(p,56)||!fill(p+48,8,0))return false;
    if(u32(p+44)==1)return fill(p+24,20,0);
    const uint32_t n=u32(p+28);unsigned first=u16(p+24),count=u16(p+26);
    return u32(p+44)==0&&n&&n<=PS_MAX_PAYLOAD&&count==required_sectors(n)&&
        first<s->data_sectors&&count<=s->data_sectors-first&&
        u32(p+36)&&u32(p+36)!=UINT32_MAX&&u32(p+40)&&u32(p+40)!=UINT32_MAX;
}
static void entry_make(const ps_store_t *s,uint8_t p[ENTRY_BYTES],const ps_info_t *info,unsigned first,bool del){
    memset(p,0,ENTRY_BYTES);memcpy(p,"PSE2",4);memcpy(p+4,s->owner,16);w32(p+20,info->key);
    if(del)w32(p+44,1);
    else {w16(p+24,(uint16_t)first);w16(p+26,(uint16_t)required_sectors(info->length));
        w32(p+28,info->length);w32(p+32,info->crc);w32(p+36,info->schema);w32(p+40,info->hardware);}
    w32(p+56,crc(p,56)); /* committed representation */
}
static bool replay(ps_store_t *s,const uint8_t p[ENTRY_BYTES],unsigned entry,bool snapshot){
    if(!entry_valid(s,p))return false;
    uint16_t at=find(s,p+4,u32(p+20));
    if(snapshot&&(at!=NO_INDEX||u32(p+44)))return false;
    if(u32(p+44)==1){
        if(at==NO_INDEX)return false;
        s->live[at]=s->live[--s->count];return true;
    }
    /* A replacement must not overwrite even its own previous extent before
       commit; validate that invariant during replay, not just at mount end. */
    unsigned first=u16(p+24),end=first+u16(p+26);
    for(unsigned i=0;i<s->count;i++){
        const ps_index_t *r=&s->live[i];
        if(first<r->first+r->sectors && r->first<end)return false;
    }
    if(at==NO_INDEX){if(s->count>=s->data_sectors)return false;at=s->count++;}
    ps_index_t *r=&s->live[at];memcpy(r->uuid,p+4,16);r->key=u32(p+20);
    r->first=u16(p+24);r->sectors=u16(p+26);r->entry=(uint16_t)entry;
    return true;
}
static bool occupancy(const ps_store_t *s,uint8_t used[PS_MAX_DATA_SECTORS]){
    memset(used,0,PS_MAX_DATA_SECTORS);
    for(unsigned i=0;i<s->count;i++){
        const ps_index_t *r=&s->live[i];
        if(!r->sectors||r->first>=s->data_sectors||r->sectors>s->data_sectors-r->first)return false;
        for(unsigned j=r->first;j<r->first+r->sectors;j++){if(used[j])return false;used[j]=1;}
    }
    return true;
}
/* An interrupted first initialization is recoverable only when the candidate
 * header is a bitwise partial programming of the known empty initial header,
 * with no committed marker and all other bytes in the entire pool erased. */
static ps_status_t empty_check(ps_store_t *s,const bank_t *b0,const bank_t *b1){
    if(!b1->blank||b0->valid||u32(b0->raw+COMMIT)==0)return PS_CORRUPT;
    uint8_t want[PS_PAGE];bank_header(s,want,1,0,0);
    for(unsigned i=0;i<PS_PAGE;i++){
        if(i>=COMMIT&&i<COMMIT+4)continue;
        if((b0->raw[i]&want[i])!=want[i])return PS_CORRUPT;
    }
    /* A partial commit marker is legitimate only after the immutable header
       was written and verified in full. */
    if(u32(b0->raw+COMMIT)!=UINT32_MAX&&memcmp(b0->raw,want,COMMIT))return PS_CORRUPT;
    ps_status_t state=blank_range(s,PS_PAGE,s->io.bytes-PS_PAGE);
    if(state!=PS_OK)return state;
    s->empty=true;return PS_EMPTY;
}
static ps_status_t scan(ps_store_t *s){
    bank_t b[2];s->mounted=false;s->empty=false;s->dirty=false;s->count=0;s->next=0;
    for(unsigned i=0;i<2;i++){ps_status_t r=bank_read(s,i,&b[i]);if(r!=PS_OK)return r;}
    bool a0=b[0].valid&&!b[0].retired,a1=b[1].valid&&!b[1].retired;
    if(!a0&&!a1)return empty_check(s,&b[0],&b[1]);
    unsigned current;
    if(a0&&a1){
        if(b[0].epoch==b[1].epoch+1u&&u32(b[1].raw+PREPARE)==0)current=0;
        else if(b[1].epoch==b[0].epoch+1u&&u32(b[0].raw+PREPARE)==0)current=1;
        else return PS_CORRUPT;
    }else current=a1?1:0;
    unsigned other=current^1u;
    bank_t *c=&b[current],*o=&b[other];
    if(o->valid){
        if(c->epoch!=o->epoch+1u||u32(o->raw+PREPARE)!=0)return PS_CORRUPT;
    }else if(!c->prepared){
        /* Only the first-ever bank may have a wholly blank peer. */
        if(c->epoch!=1||!o->blank)return PS_CORRUPT;
        ps_status_t r=blank_range(s,bank_addr(other),BANK_BYTES);if(r!=PS_OK)return r;
    }else if(u32(o->raw+COMMIT)==0){
        /* A malformed committed header is ambiguous, never silently fall
           back to a stale directory. A demonstrably retired predecessor
           undergoing erase is the only exception. */
        if(u32(c->raw+PREPARE)!=0||!o->retired||
           (o->epoch&(c->epoch-1u))!=(c->epoch-1u))return PS_CORRUPT;
    }
    s->bank=(uint8_t)current;s->epoch=c->epoch;s->prepared=c->prepared;
    uint32_t digest=UINT32_MAX;bool ended=false;
    for(unsigned i=0;i<ENTRIES;i++){
        uint8_t p[ENTRY_BYTES];if(!rd(s,entry_addr(current,i),p,sizeof p))return PS_IO;
        bool blank=fill(p,sizeof p,255);
        if(i<c->snapshot){
            if(blank||!replay(s,p,i,true))return PS_CORRUPT;
            digest=papaya_pmp2_crc_update(digest,p,sizeof p);s->next=(uint16_t)(i+1);
        }else if(ended){
            if(!blank)return PS_CORRUPT;
        }else if(blank||u32(p+COMMIT)!=0){
            ended=true;s->dirty=!blank;s->next=(uint16_t)i;
        }else {
            if(!replay(s,p,i,false))return PS_CORRUPT;
            s->next=(uint16_t)(i+1);
        }
    }
    if(~digest!=c->snapshot_crc)return PS_CORRUPT;
    uint8_t used[PS_MAX_DATA_SECTORS];if(!occupancy(s,used))return PS_CORRUPT;
    s->mounted=true;return PS_OK;
}
ps_status_t ps_mount(ps_store_t *s,const ps_backend_t *io,const uint8_t uuid[16],uint32_t hw){
    if(!s)return PS_INVALID;
    /* Inputs may alias the context on a caller-requested remount. */
    if(!io||!uuid||!io->read||!papaya_pmp2_uuid(uuid)||!hw||hw==UINT32_MAX||
       io->bytes%PS_SECTOR||io->bytes<=DATA_BASE||io->bytes>PS_MAX_POOL_BYTES){s->mounted=false;s->empty=false;return PS_INVALID;}
    ps_backend_t copy=*io;uint8_t owner[16];memcpy(owner,uuid,16);
    memset(s,0,sizeof *s);s->io=copy;memcpy(s->owner,owner,16);
    s->hardware=hw;s->data_sectors=(uint16_t)((copy.bytes-DATA_BASE)/PS_SECTOR);
    return scan(s);
}
static bool writeable(const ps_store_t *s){return s&&s->io.program&&s->io.erase;}
static bool commit_bank(const ps_store_t *s,unsigned bank,uint32_t epoch,uint32_t n,uint32_t digest){
    uint8_t h[PS_PAGE];bank_header(s,h,epoch,n,digest);
    return checked_write(s,bank_addr(bank),h,COMMIT)&&zero_word(s,bank_addr(bank)+COMMIT);
}
ps_status_t ps_init(ps_store_t *s){
    if(!writeable(s)||!s->empty)return PS_INVALID;
    /* Re-evaluate, including the whole pool, before any first erase. */
    ps_status_t r=scan(s);if(r!=PS_EMPTY)return r==PS_IO?PS_IO:PS_CORRUPT;
    s->empty=false;
    if(!erase_sector(s,0)||!commit_bank(s,0,1,0,0))return PS_IO;
    return scan(s);
}
static ps_status_t read_entry(const ps_store_t *s,const ps_index_t *r,uint8_t p[ENTRY_BYTES]){
    if(r->entry>=ENTRIES)return PS_CORRUPT;
    if(!rd(s,entry_addr(s->bank,r->entry),p,ENTRY_BYTES))return PS_IO;
    return entry_valid(s,p)&&
        !memcmp(p+4,r->uuid,16)&&u32(p+20)==r->key&&u32(p+44)==0&&
        u16(p+24)==r->first&&u16(p+26)==r->sectors?PS_OK:PS_CORRUPT;
}
static void data_header(const ps_store_t *s,const ps_info_t *info,uint8_t p[PS_PAGE]){
    memset(p,255,PS_PAGE);memcpy(p,"PSD2",4);w32(p+4,2);memcpy(p+8,s->owner,16);
    w32(p+24,info->key);w32(p+28,info->schema);w32(p+32,info->hardware);
    w32(p+36,info->length);w32(p+40,info->crc);memcpy(p+44,info->label,PS_LABEL_BYTES);
    w32(p+68,crc(p,68));
}
static ps_status_t record_info(ps_store_t *s,const ps_index_t *r,ps_info_t *info){
    uint8_t e[ENTRY_BYTES],p[PS_PAGE];
    ps_status_t status=read_entry(s,r,e);if(status!=PS_OK)return status;
    if(!rd(s,data_addr(r->first),p,sizeof p))return PS_IO;
    if(memcmp(p,"PSD2",4)||u32(p+4)!=2||memcmp(p+8,r->uuid,16)||u32(p+24)!=r->key||
       u32(p+28)!=u32(e+36)||u32(p+32)!=u32(e+40)||u32(p+36)!=u32(e+28)||
       u32(p+40)!=u32(e+32)||!papaya_pmp2_label(p+44)||u32(p+68)!=crc(p,68)||
       !fill(p+72,PS_PAGE-72,255))return PS_CORRUPT;
    if(u32(p+32)!=s->hardware)return PS_INVALID;
    if(info){
        info->key=r->key;info->schema=u32(p+28);info->hardware=u32(p+32);
        info->length=u32(p+36);info->crc=u32(p+40);memcpy(info->label,p+44,PS_LABEL_BYTES);
    }
    return PS_OK;
}
ps_status_t ps_info(ps_store_t *s,uint32_t key,ps_info_t *info){
    if(!s||!s->mounted||!info)return PS_INVALID;
    uint16_t i=find(s,s->owner,key);
    return i==NO_INDEX?PS_NOT_FOUND:record_info(s,&s->live[i],info);
}
ps_status_t ps_list(ps_store_t *s,uint16_t ordinal,ps_info_t *info){
    if(!s||!s->mounted||!info)return PS_INVALID;
    /* Stable ordering by logical key, independent of directory compaction. */
    uint32_t previous=0;bool first=true;
    for(unsigned n=0;n<=(unsigned)ordinal;n++){
        uint16_t best=NO_INDEX;
        for(uint16_t i=0;i<s->count;i++)if(!memcmp(s->live[i].uuid,s->owner,16)&&
            (first||s->live[i].key>previous)&&(best==NO_INDEX||s->live[i].key<s->live[best].key))best=i;
        if(best==NO_INDEX)return PS_NOT_FOUND;
        if(n==ordinal)return record_info(s,&s->live[best],info);
        previous=s->live[best].key;first=false;
    }
    return PS_NOT_FOUND;
}
static ps_status_t verify_data(const ps_store_t *s,unsigned first,const ps_info_t *info){
    uint8_t p[PS_PAGE];uint32_t digest=UINT32_MAX;
    for(uint32_t off=0;off<info->length;){
        size_t n=info->length-off;if(n>sizeof p)n=sizeof p;
        if(!rd(s,data_addr(first)+PS_PAGE+off,p,n))return PS_IO;
        digest=papaya_pmp2_crc_update(digest,p,n);off+=(uint32_t)n;
    }
    return ~digest==info->crc?PS_OK:PS_CORRUPT;
}
ps_status_t ps_verify(ps_store_t *s,uint32_t key){
    if(!s||!s->mounted)return PS_INVALID;
    uint16_t i=find(s,s->owner,key);if(i==NO_INDEX)return PS_NOT_FOUND;
    ps_info_t info;ps_status_t r=record_info(s,&s->live[i],&info);
    return r==PS_OK?verify_data(s,s->live[i].first,&info):r;
}
ps_status_t ps_load(ps_store_t *s,uint32_t key,ps_sink_t sink,void *ctx){
    if(!s||!s->mounted||!sink)return PS_INVALID;
    uint16_t i=find(s,s->owner,key);if(i==NO_INDEX)return PS_NOT_FOUND;
    ps_info_t info;ps_status_t r=record_info(s,&s->live[i],&info);if(r!=PS_OK)return r;
    r=verify_data(s,s->live[i].first,&info);if(r!=PS_OK)return r;
    uint8_t p[PS_PAGE];
    for(uint32_t off=0;off<info.length;){
        size_t n=info.length-off;if(n>sizeof p)n=sizeof p;
        if(!rd(s,data_addr(s->live[i].first)+PS_PAGE+off,p,n)||!sink(ctx,off,p,n))return PS_IO;
        off+=(uint32_t)n;
    }
    return PS_OK;
}
ps_status_t ps_read_verified_range(ps_store_t *s,uint32_t key,uint32_t offset,void *out,size_t n){
    if(!s||!s->mounted||!out||!n)return PS_INVALID;
    uint16_t i=find(s,s->owner,key);if(i==NO_INDEX)return PS_NOT_FOUND;
    ps_info_t info;ps_status_t r=record_info(s,&s->live[i],&info);if(r!=PS_OK)return r;
    if(offset>=info.length||n>info.length-offset)return PS_INVALID;
    return rd(s,data_addr(s->live[i].first)+PS_PAGE+offset,out,n)?PS_OK:PS_IO;
}
ps_status_t ps_space(ps_store_t *s,uint16_t *free_sectors,uint16_t *largest){
    if(!s||!s->mounted||!free_sectors||!largest)return PS_INVALID;
    uint8_t used[PS_MAX_DATA_SECTORS];if(!occupancy(s,used))return PS_CORRUPT;
    unsigned n=0,run=0,best=0;
    for(unsigned i=0;i<s->data_sectors;i++){
        if(!used[i]){n++;run++;if(run>best)best=run;}else run=0;
    }
    *free_sectors=(uint16_t)n;*largest=(uint16_t)best;return PS_OK;
}
/* Ensure an older still-active bank is retired before we reuse any data.
   If this marker tears, the already-committed new directory is authoritative. */
static ps_status_t retire_previous(ps_store_t *s){
    bank_t old;unsigned other=s->bank^1u;
    ps_status_t r=bank_read(s,other,&old);if(r!=PS_OK)return r;
    if(old.valid&&old.epoch+1u==s->epoch&&u32(old.raw+RETIRE)!=0){
        if(!zero_word(s,bank_addr(other)+RETIRE))return PS_IO;
    }
    return PS_OK;
}
static ps_status_t compact(ps_store_t *s){
    /* Only complete committed entries are copied, never obsolete references. */
    if(!zero_word(s,bank_addr(s->bank)+PREPARE))return PS_IO;
    unsigned target=s->bank^1u;
    for(unsigned k=0;k<PS_BANK_SECTORS;k++)if(!erase_sector(s,bank_addr(target)+k*PS_SECTOR))return PS_IO;
    uint32_t digest=UINT32_MAX;
    for(unsigned i=0;i<s->count;i++){
        uint8_t p[ENTRY_BYTES];ps_status_t r=read_entry(s,&s->live[i],p);if(r!=PS_OK)return r;
        if(!checked_write(s,entry_addr(target,i),p,sizeof p))return PS_IO;
        digest=papaya_pmp2_crc_update(digest,p,sizeof p);
    }
    if(!commit_bank(s,target,s->epoch+1u,s->count,~digest))return PS_IO;
    ps_status_t r=scan(s);if(r!=PS_OK)return r;
    s->mounted=false;
    return retire_previous(s);
}
static ps_status_t start_mutation(ps_store_t *s){
    s->mounted=false;
    ps_status_t r=retire_previous(s);if(r!=PS_OK)return r;
    if(s->prepared||s->dirty||s->next>=ENTRIES)return compact(s);
    return PS_OK;
}
static ps_status_t append(ps_store_t *s,const uint8_t p[ENTRY_BYTES]){
    if(s->next>=ENTRIES)return PS_CORRUPT;
    uint32_t a=entry_addr(s->bank,s->next);
    if(blank_range(s,a,ENTRY_BYTES)!=PS_OK)return PS_CORRUPT;
    /* Body first, then independent readback, then commit marker last. */
    if(!checked_write(s,a,p,COMMIT)||!zero_word(s,a+COMMIT))return PS_IO;
    return scan(s);
}
ps_status_t ps_save(ps_store_t *s,const ps_info_t *info,ps_source_t source,void *ctx){
    if(!s||!s->mounted||!writeable(s)||!info||!source||info->key==UINT32_MAX||
       !info->schema||info->schema==UINT32_MAX||info->hardware!=s->hardware||
       !info->length||info->length>PS_MAX_PAYLOAD||!papaya_pmp2_label((const uint8_t*)info->label))return PS_INVALID;
    uint16_t prior=find(s,s->owner,info->key);
    if(prior!=NO_INDEX){
        uint8_t e[ENTRY_BYTES];ps_status_t r=read_entry(s,&s->live[prior],e);
        if(r!=PS_OK)return r;
        if(u32(e+40)!=s->hardware)return PS_INVALID;
    }
    /* Do not allocate without checking all applications' committed extents. */
    uint8_t used[PS_MAX_DATA_SECTORS];if(!occupancy(s,used))return PS_CORRUPT;
    unsigned need=required_sectors(info->length),run=0,first=0;
    for(unsigned i=0;i<s->data_sectors;i++){
        if(used[i])run=0;else if(++run==need){first=i+1-need;break;}
    }
    if(run!=need)return PS_FULL;
    ps_status_t r=start_mutation(s);if(r!=PS_OK)return r;
    for(unsigned i=0;i<need;i++)if(!erase_sector(s,data_addr(first+i)))return PS_IO;
    uint8_t p[PS_PAGE];data_header(s,info,p);
    if(!checked_write(s,data_addr(first),p,sizeof p))return PS_IO;
    uint32_t digest=UINT32_MAX;
    for(uint32_t off=0;off<info->length;){
        size_t n=info->length-off;if(n>sizeof p)n=sizeof p;
        if(!source(ctx,off,p,n))return PS_IO;
        digest=papaya_pmp2_crc_update(digest,p,n);
        if(!checked_write(s,data_addr(first)+PS_PAGE+off,p,n))return PS_IO;
        off+=(uint32_t)n;
    }
    if(~digest!=info->crc)return PS_CORRUPT;
    r=verify_data(s,first,info);if(r!=PS_OK)return r;
    uint8_t e[ENTRY_BYTES];entry_make(s,e,info,first,false);
    return append(s,e);
}
ps_status_t ps_delete(ps_store_t *s,uint32_t key){
    if(!s||!s->mounted||!writeable(s)||key==UINT32_MAX)return PS_INVALID;
    uint16_t i=find(s,s->owner,key);if(i==NO_INDEX)return PS_NOT_FOUND;
    ps_info_t info;ps_status_t r=record_info(s,&s->live[i],&info);if(r!=PS_OK)return r;
    r=start_mutation(s);if(r!=PS_OK)return r;
    uint8_t e[ENTRY_BYTES];entry_make(s,e,&info,0,true);
    return append(s,e);
}
