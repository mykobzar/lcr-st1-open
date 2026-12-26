#include "calrun.h"
#include <string.h>

typedef struct { cf m; uint8_t gv, gi; } rec_t;     /* ratio with nominal gains: the factors are applied when all are known */
enum { O1, S0, H0, K0, K1, RECS };
/* The frequencies are measured in turn, round after round, so that all of them see the same contact.  The last WINDOW rounds must agree. */
#define WINDOW 5
#define ROUNDS_MAX 15
static rec_t rec[F_N][RECS], win[WINDOW][F_N][2];
static float noise[F_N][2];                         /* largest standard error in the window's readings, relative */
static cal_t work;                                  /* nominal */
static cf gain[F_N][2][8];
static float volt[2];                               /* amplitude of V in the last 10 kohm readings at 100 Hz, per range */
static uint32_t step, f, part_no, turn, slips, state, done;
static uint32_t clamps; static float low[2];         /* 100 ohm part: the two lowest ratios at 1 kHz */
static bool gains;                                  /* the gain factors come first */

static const struct { uint8_t n, what[2], range[2], groups[2]; float ohm; } plan[CAL_STEPS] = {
    [CAL_OPEN]  = { 1, { O1 }, { 1 }, { 6 }, 0 }, [CAL_SHORT] = { 1, { S0 }, { 0 }, { 6 }, 0 },
    [CAL_R100]  = { 1, { H0 }, { 0 }, { 6 }, 100 }, [CAL_R10K] = { 2, { K0, K1 }, { 0, 1 }, { 8, 4 }, 10000 },
};

static void next(void)
{
    if (gains) { meas_gains_start(f, step == CAL_OPEN ? CH_V : CH_I); return; }
    meas_init(&work);
    meas_force_range(plan[step].range[part_no]);
    meas_set(f, meas_amp[f][LEVEL_HIGH], plan[step].groups[part_no]);
}

void calrun_begin(void) { done = 0; clamps = 0; state = CAL_IDLE; cal_nominal(&work); }
void calrun_start(uint32_t s)
{
    step = s; part_no = turn = slips = 0; gains = s == CAL_OPEN || s == CAL_SHORT;
    f = gains ? F_1K : 0;                           /* 100 Hz takes the factors of 1 kHz: the noise is lower there */ if (s != CAL_R100 || !clamps) done &= ~(1u << s);
    state = CAL_BUSY;
    memset(noise, 0, sizeof noise);
    next();
}
uint32_t calrun_done(void) { return done; }
uint32_t calrun_clamps(void) { return clamps; }
float calrun_spread(void) { return clamps < 2 ? -1 : low[1] / low[0] - 1; }
bool calrun_clamped(void) { return clamps >= 6 || (clamps >= 3 && calrun_spread() < 0.0003f); }
/* true: this clamping has the least contact resistance so far */
static bool lowest(float m)
{
    bool best = !clamps || m < low[0];
    if (best) { low[1] = low[0]; low[0] = m; }
    else if (clamps < 2 || m < low[1]) low[1] = m;
    clamps++;
    return best;
}
uint32_t calrun_percent(void)
{
    uint32_t g = step == CAL_OPEN || step == CAL_SHORT ? 60 : 0;        /* share of the gain factors */
    if (state == CAL_DONE) return 100;
    if (gains) return g * (f - F_1K) / (F_N - F_1K);
    uint32_t p = g + (100 - g) * (turn * F_N + f) / (WINDOW * F_N);
    return p > 99 ? 99 : p;
}

static uint32_t stop(uint32_t s) { sig_stop(); meas_force_range(-1); return state = s; }

static bool plausible(const meas_t *m)
{
    float z = cmag(m->z);
    if (m->quality & (Q_OVERLOAD | Q_LOST)) return false;
    if (step == CAL_OPEN) return z > (f == F_1K ? 2e7f : 5e6f);
    if (step == CAL_SHORT) return z < 0.5f;
    return fabsf(z / plan[step].ohm - 1) < 0.08f && fabsf(m->z.im) < 0.06f * z;
}

static float median(const float *x)
{
    float a[WINDOW];
    for (uint32_t i = 0; i < WINDOW; i++) { uint32_t j = i; for (; j && a[j - 1] > x[i]; j--) a[j] = a[j - 1]; a[j] = x[i]; }
    return a[WINDOW / 2];
}
/* centre of the window: true if half of the readings lie closer to it than lim */
static bool centre(const cf *v, float lim, cf *c)
{
    float a[WINDOW];
    for (uint32_t i = 0; i < WINDOW; i++) a[i] = v[i].re;
    c->re = median(a);
    for (uint32_t i = 0; i < WINDOW; i++) a[i] = v[i].im;
    c->im = median(a);
    for (uint32_t i = 0; i < WINDOW; i++) a[i] = cmag(csub(v[i], *c));
    return median(a) <= lim;
}

static bool judge(void)
{
    const bool contact = step == CAL_SHORT || step == CAL_R100;         /* the contact adds the same resistance at all frequencies */
    cf v[WINDOW], c[F_N];
    for (uint32_t p = 0; p < plan[step].n; p++) {
        for (uint32_t k = 0; k < F_N; k++) {
            uint32_t q = (k + F_1K) % F_N;          /* 1 kHz first: the others are taken relative to it, round by round */
            for (uint32_t i = 0; i < WINDOW; i++) {
                const rec_t *r = &win[i][q][p];
                if (r->gv != win[0][q][p].gv || r->gi != win[0][q][p].gi) return false;
                v[i] = contact && q != F_1K ? csub(r->m, win[i][F_1K][p].m) : r->m;
            }
            float kr = cmag(work.f[q].k[plan[step].range[p]]), m = cmag(win[0][q][p].m), lim = 2 * noise[q][p] * m;
            lim += step == CAL_SHORT ? 0.005f / kr : step == CAL_OPEN ? 2e-11f * kr * m * m : 0.0005f * m;     /* 5 mohm; 20 pS; 0.05 % */
            if (!centre(v, step == CAL_OPEN && q == F_100 ? INFINITY : lim, &c[q])) return false;
            if (contact && q != F_1K) c[q] = cadd(c[q], c[F_1K]);
        }
        if (step == CAL_R100 && !lowest(c[F_1K].re)) return true;
        for (uint32_t q = 0; q < F_N; q++) rec[q][plan[step].what[p]] = (rec_t){ c[q], win[0][q][p].gv, win[0][q][p].gi };
    }
    return true;
}

uint32_t calrun_step(void)
{
    meas_t m;
    bool ok;
    if (state != CAL_BUSY) return state;
    if (gains) {
        if (!meas_gains_step(gain[f][step == CAL_OPEN ? CH_V : CH_I], &ok)) return state;
        if (!ok) return stop(CAL_BAD_PART);
        if (f == F_1K) for (uint32_t k = 0, ch = step == CAL_OPEN ? CH_V : CH_I; k < 8; k++) {
            cf g = gain[F_1K][ch][k];
            gain[F_100][ch][k] = cf_(cmag(g), cmag(g) * 0.1f * g.im / g.re);     /* a delay: a tenth of the angle */
        }
        if (++f == F_N) { f = 0; gains = false; }
        next();
        return state;
    }
    meas_step();
    if (!meas_result(&m)) return state;
    if (!plausible(&m)) {                           /* the first reading: a wrong part.  Later: the contact slipped, the round is repeated */
        if (!turn || ++slips > 3) return stop(CAL_BAD_PART);
        f = part_no = 0; next();
        return state;
    }
    if (step == CAL_R10K && f == F_100) volt[part_no] = m.v;
    win[turn % WINDOW][f][part_no] = (rec_t){ m.m, m.gv, m.gi };
    if (m.se > noise[f][part_no]) noise[f][part_no] = m.se;
    if (++part_no == plan[step].n) { part_no = 0; if (++f == F_N) { f = 0; turn++; } }
    if (!f && !part_no && turn >= WINDOW) {
        if (judge()) { done |= 1u << step; return stop(CAL_DONE); }
        if (turn >= ROUNDS_MAX) return stop(CAL_UNSTEADY);
    }
    next();
    return state;
}

static cf fixed(uint32_t q, uint32_t what)
{
    const rec_t *r = &rec[q][what];
    return cmul(r->m, cdiv(cscale(gain[q][CH_I][r->gi], (float)(1u << r->gv)), cscale(gain[q][CH_V][r->gv], (float)(1u << r->gi))));
}

bool calrun_solve(cal_t *out, float r100, float r10k)
{
    cal_t c;
    float part = r10k;                              /* the 10 kohm part: given, or as seen at 1 kHz */
    if (done != (1u << CAL_STEPS) - 1) return false;
    cal_nominal(&c);
    for (uint32_t q = F_N; q-- > 0; ) {
        /* At 100 Hz the second harmonic of the mains is far stronger than the current through the stray and turns slowly.  The stray
         * is a capacitance: its value from 10 kHz serves. */
        const cf y100 = cf_(0, c.f[F_10K].yo.im * (float)sig_freq[F_100].hz / (float)sig_freq[F_10K].hz);
        cal_raw_t r = { fixed(q, O1), fixed(q, S0), fixed(q, H0), fixed(q, K0), fixed(q, K1) };
        memcpy(c.f[q].g, gain[q], sizeof gain[q]);
        if (!cal_solve(&c.f[q], &r, r100, q == F_100 ? part : r10k, q == F_100 ? &y100 : 0)) return false;
        if (q == F_1K && !(part > 0)) part = cmag(cal_z(&c.f[q], 1, r.r10k_1));
        if (q == F_100) {                           /* same part, V 100 times I: what is left is the bend */
            cf e = csub(cdiv(cal_z(&c.f[q], 0, r.r10k_0), cf_(part, 0)), cf_(1, 0));
            if (cmag(e) > 0.02f || !(volt[0] > 100)) return false;
            cf bend = c.f[q].bend = cscale(e, 1 / (volt[0] * (1 - 1 / cmag(r.r10k_0))));
            /* the closed jaws are bent as well: there I has the full amplitude, about that of V now, and V almost none */
            r.short0 = cal_unbend(&c.f[q], r.short0, cmag(r.short0) * volt[0]);
            if (!cal_solve(&c.f[q], &r, r100, part, &y100)) return false;
            c.f[q].bend = bend;
        }
    }
    c.level = 1;
    *out = c;
    return true;
}
