/* Diode test and continuity, both on the 100 ohm range.  Portable. */
#ifndef PROBE_H
#define PROBE_H
#include "sig.h"

/* ---- diode: the I-V curve from one period of the 100 Hz sine.  The inputs are AC coupled; the coupling is undone, its time constant
 * and the zero of the current come from the half period in which the part blocks, the zero of the voltage from the source (mean 0). */
#define DIODE_N 480
#define DIODE_MA 3
enum { DIODE_NONE, DIODE_OK, DIODE_BOTH };          /* no current up to the open voltage; rectifies; conducts both ways */
extern const float diode_ma[DIODE_MA];              /* 0.3, 1, 3 mA */
typedef struct {
    uint8_t kind; int8_t pol;                       /* pol +1: conducts while the V input is positive */
    float mv[DIODE_MA];                             /* forward voltage at diode_ma, NAN = not reached */
    float pk_ma, pk_mv;                             /* highest current and the voltage there */
    float rate;                                     /* 1 / time constant found, 1/s; 0 = nominal used */
    float rest;                                     /* rms of the current while blocking, codes: quality of the result */
} diode_t;
void diode_eval(diode_t *d, float *v, float *i);    /* one period each, DIODE_N points, ADC codes at gain 1; both are changed */
void diode_start(void);
bool diode_step(diode_t *d);                        /* true once per result, about 10 per second */

/* ---- continuity: 1 kHz, only the current is watched, a decision every 5 ms */
void cont_start(float ohm_on);                      /* off again 20 % above */
bool cont_step(bool *on, float *ohm);               /* true once per 5 ms block; ohm is an estimate from nominal values */
#endif
