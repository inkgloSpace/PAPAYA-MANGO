#ifndef PAPAYA_PRESET_FORMAT_H
#define PAPAYA_PRESET_FORMAT_H
/* PMP2 wire format. Validation only; no flash addresses or write API. */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#define PAPAYA_PMP2_BLOCK_BYTES 512u
#define PAPAYA_PMP2_HEADER_BYTES 80u
#define PAPAYA_PMP2_DATA_BYTES 424u
#define PAPAYA_PMP2_MAX_PAYLOAD 16384u
#define PAPAYA_PMP2_MAX_BLOCKS 39u
#define PAPAYA_PMP2_LABEL_BYTES 24u

static inline uint16_t papaya_pmp2_u16(const uint8_t *p) {
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}
static inline uint32_t papaya_pmp2_u32(const uint8_t *p) {
    return papaya_pmp2_u16(p) | ((uint32_t)papaya_pmp2_u16(p+2) << 16);
}
static inline uint32_t papaya_pmp2_crc_update(uint32_t crc,const uint8_t *p,size_t n) {
    while(n--) {
        crc^=*p++;
        for(unsigned b=0;b<8;b++) crc=(crc>>1)^(0xEDB88320u & (0u-(crc&1u)));
    }
    return crc;
}
static inline bool papaya_pmp2_uuid(const uint8_t *p) {
    return (p[6]&0xf0u)==0x40u && (p[8]&0xc0u)==0x80u;
}
static inline bool papaya_pmp2_zero(const uint8_t *p,size_t n) {
    while(n--) if(*p++)return false;
    return true;
}
static inline bool papaya_pmp2_label(const uint8_t *p) {
    unsigned i=0;
    for(;i<PAPAYA_PMP2_LABEL_BYTES && p[i];i++) {
        unsigned c=p[i];
        if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||
            c==' '||c=='_'||c=='-'||c=='.'))return false;
    }
    return i<PAPAYA_PMP2_LABEL_BYTES && papaya_pmp2_zero(p+i,PAPAYA_PMP2_LABEL_BYTES-i);
}
/* This does not establish whole-file integrity. Confirm matching headers,
 * every unique block, payload CRC, and active application UUID before saving. */
static inline bool papaya_pmp2_block_valid(const uint8_t *p) {
    if (!p || memcmp(p,"PMP2",4) || papaya_pmp2_u16(p+4)!=2 ||
        papaya_pmp2_u16(p+6)!=PAPAYA_PMP2_HEADER_BYTES || !papaya_pmp2_uuid(p+8) ||
        !papaya_pmp2_u32(p+24) || papaya_pmp2_u32(p+24)==UINT32_MAX ||
        papaya_pmp2_u32(p+28)==UINT32_MAX || !papaya_pmp2_u32(p+32) ||
        papaya_pmp2_u32(p+32)==UINT32_MAX || !papaya_pmp2_zero(p+48,8) ||
        !papaya_pmp2_label(p+56) || memcmp(p+504,"END2",4))return false;
    uint32_t length=papaya_pmp2_u32(p+36);
    unsigned index=papaya_pmp2_u16(p+44),count=papaya_pmp2_u16(p+46);
    if (!length || length>PAPAYA_PMP2_MAX_PAYLOAD ||
        count!=(length+PAPAYA_PMP2_DATA_BYTES-1u)/PAPAYA_PMP2_DATA_BYTES ||
        index>=count)return false;
    unsigned used=length-index*PAPAYA_PMP2_DATA_BYTES;
    if(used>PAPAYA_PMP2_DATA_BYTES)used=PAPAYA_PMP2_DATA_BYTES;
    return papaya_pmp2_zero(p+PAPAYA_PMP2_HEADER_BYTES+used,PAPAYA_PMP2_DATA_BYTES-used) &&
        ~papaya_pmp2_crc_update(UINT32_MAX,p,508)==papaya_pmp2_u32(p+508);
}
/* Ignore only the per-block index. Everything else must agree. */
static inline bool papaya_pmp2_same_record(const uint8_t *a,const uint8_t *b) {
    return !memcmp(a,b,44) && !memcmp(a+46,b+46,PAPAYA_PMP2_HEADER_BYTES-46);
}
#endif
