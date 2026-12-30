#ifndef PAPAYA_DYNAMIC_STORAGE_H
#define PAPAYA_DYNAMIC_STORAGE_H
/* Private shared storage engine. Backend offsets are relative to a separately
 * authorized pool. No target adapter or raw public flash access is exposed. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define PS_SECTOR 4096u
#define PS_PAGE 256u
#define PS_BANK_SECTORS 4u
#define PS_MAX_DATA_SECTORS 223u
#define PS_MAX_POOL_BYTES ((2u*PS_BANK_SECTORS+PS_MAX_DATA_SECTORS)*PS_SECTOR)
#define PS_MAX_PAYLOAD 16384u
#define PS_LABEL_BYTES 24u

typedef enum {
    PS_OK=0, PS_EMPTY, PS_NOT_FOUND, PS_INVALID, PS_FULL, PS_IO, PS_CORRUPT
} ps_status_t;
typedef struct {
    void *ctx;
    uint32_t bytes;
    bool (*read)(void *,uint32_t,void *,size_t);
    bool (*program)(void *,uint32_t,const void *,size_t);
    bool (*erase)(void *,uint32_t);
} ps_backend_t;
typedef struct {
    uint8_t uuid[16];
    uint32_t key;
    uint16_t first,sectors,entry;
} ps_index_t;
typedef struct {
    ps_backend_t io;
    uint8_t owner[16];
    uint32_t hardware,epoch;
    uint16_t count,next,data_sectors;
    uint8_t bank;
    bool mounted,dirty,prepared,empty;
    ps_index_t live[PS_MAX_DATA_SECTORS];
} ps_store_t;
typedef struct {
    uint32_t key,schema,hardware,length,crc;
    char label[PS_LABEL_BYTES];
} ps_info_t;
typedef bool (*ps_source_t)(void *,uint32_t,void *,size_t);
typedef bool (*ps_sink_t)(void *,uint32_t,const void *,size_t);

/* No mutation on mount. Context is caller-owned, bound to one UUID + hardware.
 * Read-only backends may omit program/erase. On PS_EMPTY init may be explicit.
 * Exclusive backend ownership is required from mount through final operation.
 * No reentrancy/concurrent writers/ISR calls. Mutating IO errors can invalidate
 * the context; remount before retrying. Discard any sink output on failure. */
ps_status_t ps_mount(ps_store_t *,const ps_backend_t *,const uint8_t uuid[16],uint32_t hardware);
ps_status_t ps_init(ps_store_t *);
ps_status_t ps_save(ps_store_t *,const ps_info_t *,ps_source_t,void *);
ps_status_t ps_delete(ps_store_t *,uint32_t key);
ps_status_t ps_info(ps_store_t *,uint32_t key,ps_info_t *);
ps_status_t ps_list(ps_store_t *,uint16_t ordinal,ps_info_t *);
ps_status_t ps_load(ps_store_t *,uint32_t key,ps_sink_t,void *);
ps_status_t ps_verify(ps_store_t *,uint32_t key);
/* For read-only export after ps_verify has checked full CRC under exclusive
 * ownership. Still validates metadata and bounds, not the whole CRC again. */
ps_status_t ps_read_verified_range(ps_store_t *,uint32_t key,uint32_t offset,void *,size_t);
/* Space is global committed-data occupancy. Transaction needs a free extent;
 * reclaimable orphan data are excluded from the directory, not from NOR wear. */
ps_status_t ps_space(ps_store_t *,uint16_t *free_sectors,uint16_t *largest_extent);
#ifdef __cplusplus
}
#endif
#endif
