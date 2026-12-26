/* One calibration run on a working copy.  The user puts a part in, calrun_start() measures it at all frequencies, calrun_step()
 * tells the progress.  Nothing is changed until calrun_solve() has accepted the whole set. */
#ifndef CALRUN_H
#define CALRUN_H
#include "meas.h"
enum { CAL_OPEN, CAL_SHORT, CAL_R100, CAL_R10K, CAL_STEPS };
enum { CAL_IDLE, CAL_BUSY, CAL_DONE, CAL_BAD_PART, CAL_UNSTEADY };
/* calrun_step() leaves meas with its own table: call meas_init() with the table in use afterwards */
void calrun_begin(void);                            /* forgets the steps done before */
/* CAL_R100 may be started again with the part clamped anew: contact resistance only adds, so the lowest reading is kept.  A failed or
 * higher clamping changes nothing. */
void calrun_start(uint32_t step);
uint32_t calrun_clamps(void);                       /* accepted clampings of the 100 ohm part since calrun_begin() */
float calrun_spread(void);                          /* the two lowest of them differ by this, relative; < 0: fewer than two */
bool calrun_clamped(void);                          /* enough: at least 3, the two lowest within 0.03 %; or 6 */
uint32_t calrun_step(void);                         /* call from the main loop instead of meas_step while busy */
uint32_t calrun_percent(void);
uint32_t calrun_done(void);                         /* mask of finished steps */
bool calrun_solve(cal_t *out, float r100, float r10k);      /* r10k = 0: range transfer by the same part, value not needed */
#endif
