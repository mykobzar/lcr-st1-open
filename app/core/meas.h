/* One reading = several groups V I I V at fixed gains, no history between readings.  meas_step() is called from the main loop,
 * takes finished blocks from sig and never waits. */
#ifndef MEAS_H
#define MEAS_H
#include "calib.h"

enum { LEVEL_LOW, LEVEL_HIGH, LEVEL_N };            /* 0.3 V and 0.5 V RMS at open jaws */
extern const uint16_t meas_amp[F_N][LEVEL_N];       /* DAC amplitude */
#define MEAS_GROUPS 32
#define MEAS_NORMAL 6                               /* 0.3 s, 0.2 s at 10 kHz; fewer cannot reject a bounce */
enum { Q_BASIC = 1, Q_OVERLOAD = 2, Q_NOISY = 4, Q_DROPPED = 8, Q_OPEN = 16, Q_LOST = 32 };

typedef struct {
    uint32_t seq;
    cf m, z;                                        /* raw ratio after the gain factors; corrected impedance */
    float se;                                       /* standard error of m, relative */
    float ez;                                       /* standard error of z in ohm: near a short it is far more than se * |z| */
    float v;                                        /* peak voltage on the part, ADC codes at gain 1 */
    uint8_t freq, range, gv, gi, groups, kept, quality;
} meas_t;

void meas_init(const cal_t *cal);
void meas_set(uint32_t freq, uint32_t amp, uint32_t groups);    /* groups per reading, 4..MEAS_GROUPS; starts again */
void meas_force_range(int range);                   /* -1 = automatic */
void meas_step(void);
bool meas_result(meas_t *r);                        /* true once per reading */
uint32_t meas_ranging(void);                        /* gain or range changes since the last reading */

/* gain factors: jaws open for V, closed for I (range 0).  Returns false while it runs; ok tells the outcome */
void meas_gains_start(uint32_t freq, uint32_t ch);
bool meas_gains_step(cf *g, bool *ok);              /* g[0..7] */
#endif
