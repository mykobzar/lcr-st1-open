/* What the screen shows, from Z and the real frequency. */
#ifndef DERIVE_H
#define DERIVE_H
#include "cplx.h"
typedef struct { float z, theta_deg, rs, xs, rp, cs, cp, ls, lp, d, q; } derived_t;   /* cs, cp, ls, lp signed: negative = the other kind */
void derive(derived_t *o, cf z, float hz);
#endif
