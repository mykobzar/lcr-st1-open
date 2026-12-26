#include "zero.h"
#include "inst.h"
#include "meas.h"
#define READS 4
static const uint8_t order[F_N] = { F_1K, F_10K, F_100 };
static uint32_t state, k, n;
static bool open;
static cf sum[F_N], first;
static float spread;

static void next(void) { meas_set(order[k], meas_amp[order[k]][LEVEL_HIGH], 8); }
void zero_start(void)
{
    state = ZERO_BUSY; k = n = 0; spread = 0;
    for (uint32_t i = 0; i < F_N; i++) sum[i] = cf_(0, 0);
    meas_init(&cal_now); meas_force_range(-1);
    next();
}
uint32_t zero_percent(void) { return state == ZERO_DONE ? 100 : 100 * (k * READS + n) / (F_N * READS); }
bool zero_is_open(void) { return open; }
static uint32_t stop(uint32_t s) { sig_stop(); return state = s; }

uint32_t zero_step(void)
{
    meas_t m;
    if (state != ZERO_BUSY) return state;
    meas_step();
    if (!meas_result(&m)) return state;
    float z = cmag(m.z), w = 6.28318531f * (float)sig_freq[m.freq].hz;
    if (m.quality & Q_LOST) return state;
    if (!k && !n) {
        if (z > 3e7f) open = true; else if (z < 0.3f && m.range == 0) open = false; else return stop(ZERO_NEITHER);
    }
    if (open ? z < 0.2f / (w * 1e-12f) : z > 0.4f || m.range) return stop(ZERO_MOVED);     /* more than 5 pF; a contact that opened */
    cf x = open ? cdiv(cf_(1, 0), m.z) : m.z;       /* what the present correction leaves */
    if (!n) first = x;
    float d = cmag(csub(x, first));
    if (open) d *= 1e12f / w; else d *= 1000;       /* pF, mohm */
    if (m.freq != F_100 && d > spread) spread = d;
    sum[m.freq] = cadd(sum[m.freq], x);
    if (++n == READS) {
        n = 0;
        if (spread > (open ? 0.1f : 5.0f)) return stop(ZERO_MOVED);
        if (++k == F_N) return stop(ZERO_DONE);
        next();
    }
    return state;
}

void zero_result(zero_t *r, cal_t *out)
{
    *out = cal_now;
    for (uint32_t f = 0; f < F_N; f++) {
        cf x = cscale(sum[f], 1.0f / READS);
        if (open) out->f[f].yo = cadd(cal_now.f[f].yo, x); else out->f[f].zs = cadd(cal_now.f[f].zs, x);
    }
    /* the mains at 100 Hz is stronger than the stray: its capacitance is taken from 10 kHz, as in calrun */
    if (open) out->f[F_100].yo = cf_(0, out->f[F_10K].yo.im * 0.01f);
    float w = 6.28318531e4f;
    r->open = open;
    r->value = open ? out->f[F_10K].yo.im / w : out->f[F_1K].zs.re;
    r->change = r->value - (open ? cal_now.f[F_10K].yo.im / w : cal_now.f[F_1K].zs.re);
}
