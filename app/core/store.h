/* The stored record in two copies; the settings page of the factory firmware is never addressed here.  A save writes the older copy, so a power cut at any moment
 * leaves the newer one valid. */
#ifndef STORE_H
#define STORE_H
#include "inst.h"
#define STORE_PAGE 2048
enum { STORE_OK, STORE_EMPTY, STORE_BAD, STORE_LOW_BATTERY, STORE_WRITE_FAILED };
uint32_t store_load(cal_t *cal, settings_t *set);   /* STORE_OK: both are set (a record of version 1 has no settings: set stays); else nothing is touched */
uint32_t store_save(const cal_t *cal, const settings_t *set);       /* never erases the only valid copy */
uint32_t store_seq(void);                           /* number of the newest valid record, 0 = none */
#endif
