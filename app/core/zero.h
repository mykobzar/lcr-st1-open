/* Zeroing: what the jaws themselves add is measured again and replaces that part of the calibration in use.  Closed jaws give the series
 * part (zs), open jaws the stray (yo); the scale is not touched. */
#ifndef ZERO_H
#define ZERO_H
#include "calib.h"
enum { ZERO_IDLE, ZERO_BUSY, ZERO_DONE, ZERO_NEITHER, ZERO_MOVED };
typedef struct { bool open; float value, change; } zero_t;     /* closed: ohm at 1 kHz; open: farad at 10 kHz */
void zero_start(void);
uint32_t zero_step(void);                           /* leaves meas_init() to the caller at the end, as calrun does */
uint32_t zero_percent(void);
bool zero_is_open(void);
void zero_result(zero_t *r, cal_t *out);            /* after ZERO_DONE; cal_now is not changed */
#endif
