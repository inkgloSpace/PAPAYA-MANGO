#ifndef PAPAYA_STORAGE_POOL_H
#define PAPAYA_STORAGE_POOL_H
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
/* Permanent UUID pool candidate in bank B's former future reserve.
 * No address outside [BASE, END) can pass either physical adapter. */
#define PAPAYA_STORAGE_POOL_BASE 0xF17000u
#define PAPAYA_STORAGE_POOL_END  0xFFE000u
#define PAPAYA_STORAGE_POOL_BYTES (PAPAYA_STORAGE_POOL_END-PAPAYA_STORAGE_POOL_BASE)
static inline bool papaya_pool_range(uint32_t off,size_t n){
    return off<PAPAYA_STORAGE_POOL_BYTES&&n&&n<=PAPAYA_STORAGE_POOL_BYTES-off;
}
#endif
