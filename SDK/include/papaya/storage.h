#ifndef PAPAYA_STORAGE_H
#define PAPAYA_STORAGE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define PAPAYA_STORAGE_MAX_BYTES 16384u
#define PAPAYA_STORAGE_LABEL_BYTES 24u
typedef enum {
    PAPAYA_STORAGE_OK=0, PAPAYA_STORAGE_NOT_FOUND, PAPAYA_STORAGE_INVALID,
    PAPAYA_STORAGE_FULL, PAPAYA_STORAGE_IO, PAPAYA_STORAGE_CORRUPT,
    PAPAYA_STORAGE_BUSY, PAPAYA_STORAGE_UNAVAILABLE, PAPAYA_STORAGE_TOO_SMALL
} papaya_storage_status_t;
typedef struct {
    uint32_t key,schema,length;
    char label[PAPAYA_STORAGE_LABEL_BYTES];
} papaya_storage_info_t;
/* Optional exclusive foreground session. Stop SDK timer, release real-time
 * DAC writer, and papaya_dac_stop() if initialized before opening.
 * Requires the running UUID application's installed manifest. No automatic
 * formatting; known blank storage initializes on the first valid save only.
 * Stop all custom real-time writers too. Never call from an interrupt. */
papaya_storage_status_t papaya_storage_open(void);
papaya_storage_status_t papaya_storage_close(void);
papaya_storage_status_t papaya_storage_save(uint32_t key,uint32_t schema,const char *label,const void *data,size_t bytes);
/* Read info first to size the caller's buffer. Output is usable only on OK.
 * No schema conversion; the app decides how to interpret the payload. */
papaya_storage_status_t papaya_storage_load(uint32_t key,void *data,size_t capacity,papaya_storage_info_t *info);
papaya_storage_status_t papaya_storage_info(uint32_t key,papaya_storage_info_t *info);
papaya_storage_status_t papaya_storage_list(uint16_t ordinal,papaya_storage_info_t *info);
papaya_storage_status_t papaya_storage_delete(uint32_t key);
/* Global free/contiguous space in 4096-byte sectors, not a per-app quota. */
papaya_storage_status_t papaya_storage_space(uint16_t *free_sectors,uint16_t *largest_extent);
#ifdef __cplusplus
}
#endif
#endif
