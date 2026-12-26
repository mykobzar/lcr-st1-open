/* Generator settings, blocks (phasor sums made in the sampling interrupt) and raw captures. Integer sums only: the PC
 * repeats them exactly from the raw samples. */
#ifndef SIG_H
#define SIG_H
#include "hal.h"

enum { F_100, F_1K, F_10K, F_N };
typedef struct { uint16_t hz, dac_n, dac_ticks, adc_ticks, ns; } sig_freq_t;    /* ns = ADC samples per period */
extern const sig_freq_t sig_freq[F_N];

typedef struct { uint8_t ch, gain; } sig_step_t;    /* ch 0 = I, 1 = V */
typedef struct {
    uint32_t seq;                                   /* number of the block since the start, gaps = lost blocks */
    sig_step_t set;
    uint8_t first;                                  /* buffer half the block began in */
    uint8_t halves;
    uint16_t min, max;
    int64_t re, im;                                 /* sum x*cos, -sum x*sin, table amplitude SIG_SCALE */
    uint32_t sx; uint64_t sxx;
} sig_block_t;
#define SIG_SCALE 32767
#define SIG_STEPS 16
#define SIG_CAP_HALVES 16
#define SIG_CAP (SIG_CAP_HALVES * SIG_HALF)

typedef struct { uint8_t freq, range; uint16_t amp; } sig_set_t;
extern sig_set_t sig_set;                           /* what is running */

void sig_start(uint32_t freq, uint32_t amp, uint32_t range);        /* restarts both timers; stops blocks and captures */
void sig_pga(sig_step_t s);                                         /* stops blocks; sets the path that raw captures see */
sig_step_t sig_path(void);
void sig_run(const sig_step_t *steps, uint32_t n, uint32_t halves, uint32_t skip);  /* endless; halves even; skip = halves dropped after a switch */
void sig_hold(uint32_t halves);                      /* right after sig_run: drop that many halves more, for a slow settling */
/* Right after sig_run, 100 Hz only: the generator changes its sign before step at (1..n-1) of every round.  Blocks are corrected for the
 * sign, so anything that does not come from the generator (mains) changes its sign instead and cancels in the sum of a round. */
void sig_flip(uint32_t at);
void sig_stop(void);
bool sig_block(sig_block_t *b);                     /* next finished block */
uint32_t sig_lost(void);                            /* halves the interrupt missed */
uint32_t sig_dropped(void);                         /* blocks that found the queue full */

/* raw capture of whole halves; if sw is given the path is switched after half sw_after, the positions are in sig_capinfo */
bool sig_capture(uint32_t halves, const sig_step_t *sw, uint32_t sw_after);
bool sig_captured(void);
extern uint16_t sig_cap[SIG_CAP];
extern struct sig_capinfo { uint8_t first; uint16_t sw_from, sw_to; uint32_t lost; } sig_capinfo;
#endif
