#ifndef PAPAYA_CV_STATE_H
#define PAPAYA_CV_STATE_H
#include <stdint.h>
/* NDTR: 8..5 writes A, 4..1 writes B. Read the completed opposite half.
 * Return -1 for a reload boundary or uncompleted half. */
int cv_completed_half(uint32_t remaining,uint32_t flags);
#endif
