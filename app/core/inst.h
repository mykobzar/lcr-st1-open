/* What the whole instrument shares: the calibration in use and the user's settings. */
#ifndef INST_H
#define INST_H
#include "calib.h"
enum { MODEL_AUTO, MODEL_SERIES, MODEL_PARALLEL, MODEL_N };
typedef struct { uint8_t level, model, beep_ohm, sound, off_min, light, bright, r180;      /* 8 bytes: version 2 of the record */
    uint8_t tol, ref, verdict, wheel;                    /* 12 bytes: version 3 */
    int16_t clk; uint8_t no_keep, spare; } settings_t;       /* clk: error of the free clock, 1e-5; no_keep: open jaws clear the value */
/* stored: new fields at the end, with a new VERSION in store.c */
/* wheel: 0 = towards the handle is the next one; 1 = towards the probes */
enum { REF_SERIES, REF_MEASURED };
enum { VERDICT_SILENT, VERDICT_PASS, VERDICT_FAIL };
extern cal_t cal_now;
extern settings_t set_now;
uint32_t inst_init(void);                           /* defaults, then the stored record; returns STORE_* */
bool settings_ok(const settings_t *s);
#endif
