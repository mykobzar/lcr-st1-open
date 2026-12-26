/* Corrections. The model: the source has about 100 ohm in series on both
 * ranges, the current goes into an amplifier with 100 ohm or 10 kohm feedback.  So I = V * Rf / Z and the raw ratio is
 *     m = (V / g[V][gv]) / (I / g[I][gi]),   D = K[range] * m - Zs,   Z = D / (1 - D * Yo)
 * Zs = jaws and contact in series, Yo = stray between the jaws; both belong to the jaws and serve both ranges.  With the jaws
 * closed the 10 kohm amplifier is overloaded, so Zs can only be measured on the 100 ohm range. */
#ifndef CALIB_H
#define CALIB_H
#include <stdint.h>
#include <stdbool.h>
#include "cplx.h"
#include "sig.h"
enum { CH_I, CH_V };
/* bend: at 100 Hz a channel's transfer changes with the amplitude at its input, 1 + bend * codes (coupling capacitors:
 * the phase follows the level).  It cancels while V = I and matters when one of them is small. */
typedef struct { cf g[2][8], k[2], zs, yo, bend; } cal_freq_t;
typedef struct { cal_freq_t f[F_N]; uint8_t level; } cal_t;     /* level 0 = nominal, 1 = calibrated */
void cal_nominal(cal_t *c);
cf cal_unbend(const cal_freq_t *c, cf m, float v);  /* v = amplitude of V, codes at gain 1; that of I is v / |m| */
cf cal_z(const cal_freq_t *c, uint32_t range, cf m);

/* raw ratios of one calibration run at one frequency, already divided by the gain factors */
typedef struct { cf open1, short0, r100_0, r10k_0, r10k_1; } cal_raw_t;
/* r100 = true value of the 100 ohm part, r10k = true value of the 10 kohm part or 0: then the range is transferred from the 100 ohm one */
/* yo: the stray when it is known already, or 0 = take it from open1 */
bool cal_solve(cal_freq_t *c, const cal_raw_t *raw, float r100, float r10k, const cf *yo_known);
#endif
