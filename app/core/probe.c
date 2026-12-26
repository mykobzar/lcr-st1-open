#include "probe.h"
#include <math.h>

#define MV_CODE (3300.0f / 4096)                    /* 3.3 V reference, gain 1 */
#define RF 100.0f
#define RO 100.7f                                   /* source resistance */
#define RATE 120.0f                                 /* nominal 1 / 8.3 ms */
const float diode_ma[DIODE_MA] = { 0.3f, 1, 3 };
#define DIODE_AMP 935                               /* above 1000 the source is bent and its mean is no longer zero */

static float mean(const float *x) { float s = 0; for (int k = 0; k < DIODE_N; k++) s += x[k]; return s / DIODE_N; }

/* y -> x of the high pass x' = y' + rate * y; periodic, mean 0 */
static void undo(float *y, float rate)
{
    float s = 0, h = rate * 0.01f / DIODE_N, m = mean(y);
    for (int k = 0; k < DIODE_N; k++) { float a = y[k] - m; s += a; y[k] = a + h * (s - 0.5f * a); }
    m = mean(y);
    for (int k = 0; k < DIODE_N; k++) y[k] -= m;
}

/* slope of x over the points where the part blocks (source below -0.35 of its peak), per point; also their mean and rms */
static bool blocked(const float *v, const float *i, const float *x, float *slope, float *avg, float *rms)
{
    float top = 0, n = 0, sx = 0, st = 0, stt = 0, sxt = 0, sxx = 0;
    int a = 0;
    for (int k = 0; k < DIODE_N; k++) { float s = v[k] + i[k] * (RO / RF); if (s > top) { top = s; a = k; } }
    for (int k = 0; k < DIODE_N; k++) {             /* starts at the positive peak: the blocked part does not wrap round */
        int j = (a + k) % DIODE_N;
        if (v[j] + i[j] * (RO / RF) > -0.35f * top) continue;
        float t = (float)(k - DIODE_N / 2);
        n++; sx += x[j]; st += t; stt += t * t; sxt += x[j] * t; sxx += x[j] * x[j];
    }
    if (n < DIODE_N / 10) return false;
    *slope = (n * sxt - sx * st) / (n * stt - st * st);
    *avg = sx / n;
    float var = sxx / n - *avg * *avg;
    *rms = var > 0 ? sqrtf(var) : 0;
    return true;
}

void diode_eval(diode_t *d, float *v, float *i)
{
    static float c[DIODE_N];                        /* change of i per unit of rate */
    float hi = -1e9f, lo = 1e9f, m, s0, s1, a, r;
    d->kind = DIODE_NONE; d->pol = 0; d->pk_ma = 0; d->pk_mv = NAN; d->rate = d->rest = 0;
    for (int k = 0; k < DIODE_MA; k++) d->mv[k] = NAN;
    undo(v, RATE); undo(i, RATE);
    for (int k = 0; k < DIODE_N; k++) { if (i[k] > hi) hi = i[k]; if (i[k] < lo) lo = i[k]; }
    if (hi - lo < 6) return;                        /* below 0.05 mA */
    /* a rectified half wave has 0.68 of its height above the mean and 0.32 below; a resistor has equal halves */
    if (fminf(hi, -lo) > 0.65f * fmaxf(hi, -lo)) { d->kind = DIODE_BOTH; d->pk_ma = 0.5f * (hi - lo) * MV_CODE / RF; return; }
    d->pol = hi > -lo ? 1 : -1;
    if (d->pol < 0) for (int k = 0; k < DIODE_N; k++) { v[k] = -v[k]; i[k] = -i[k]; }
    /* the true rate: the blocked current must not slope.  First order in the small correction, twice */
    float rate = RATE;
    for (int pass = 0; pass < 2; pass++) {
        float s = 0;
        for (int k = 0; k < DIODE_N; k++) { s += i[k]; c[k] = (s - 0.5f * i[k]) * (0.01f / DIODE_N); }
        if (!blocked(v, i, i, &s0, &a, &r) || !blocked(v, i, c, &s1, &a, &r) || fabsf(s1) < 1e-9f) break;
        float dr = -s0 / s1;
        if (rate + dr < 60 || rate + dr > 220) { rate = 0; break; }     /* not the coupling: the part leaks */
        rate += dr;
        for (int q = 0; q < 2; q++) {
            float *x = q ? v : i, t = 0, u;
            for (int k = 0; k < DIODE_N; k++) { t += x[k]; u = x[k]; x[k] += dr * (0.01f / DIODE_N) * (t - 0.5f * u); }
            m = mean(x);
            for (int k = 0; k < DIODE_N; k++) x[k] -= m;
        }
    }
    d->rate = rate;
    if (!blocked(v, i, i, &s0, &a, &r)) return;
    d->rest = r; d->kind = DIODE_OK;
    float off = -a * (RO / RF);                     /* mean of v + (i - a) RO / RF: v and i have mean 0 */
    for (int k = 0; k < DIODE_N; k++) { i[k] = (i[k] - a) * MV_CODE / RF; v[k] = (v[k] - off) * MV_CODE; }     /* mA, mV */
    for (int k = 0; k < DIODE_N; k++) if (i[k] > d->pk_ma) { d->pk_ma = i[k]; d->pk_mv = v[k]; }
    for (int q = 0; q < DIODE_MA; q++) {            /* line through the points within 25 %, read at the wanted current */
        float n = 0, sx = 0, sy = 0, sxx = 0, sxy = 0, w = diode_ma[q];
        for (int k = 0; k < DIODE_N; k++) if (fabsf(i[k] - w) < 0.25f * w) { float x = i[k] - w; n++; sx += x; sy += v[k]; sxx += x * x; sxy += x * v[k]; }
        float det = n * sxx - sx * sx;
        if (n >= 4 && d->pk_ma > w && det > 0) d->mv[q] = (sy * sxx - sx * sxy) / det;
    }
}

static bool waiting;
static void again(void) { static const sig_step_t cur = { 0, 0 }; sig_pga((sig_step_t){ 1, 0 }); sig_capture(16, &cur, 8); waiting = true; }
void diode_start(void)
{
    if (sig_set.freq != F_100 || sig_set.range || sig_set.amp != DIODE_AMP) sig_start(F_100, DIODE_AMP, 0);
    again();
}

bool diode_step(diode_t *d)
{
    static float v[DIODE_N], i[DIODE_N];
    if (!waiting || !sig_captured()) return false;
    waiting = false;
    if (sig_capinfo.lost) { again(); return false; }
    /* halves 0 and 1 follow a switch, as do 8 and 9: 3 periods of V and 3 of I remain; 8 samples per point */
    for (uint32_t k = 0; k < DIODE_N; k++) {
        uint32_t p = (k * 8 + (sig_capinfo.first ? SIG_HALF : 0)) % (2 * SIG_HALF), sv = 0, si = 0;
        for (uint32_t t = 1; t < 4; t++) for (uint32_t j = 0; j < 8; j++) { sv += sig_cap[t * 2 * SIG_HALF + p + j]; si += sig_cap[(t + 4) * 2 * SIG_HALF + p + j]; }
        v[k] = (float)sv / 24; i[k] = (float)si / 24;
    }
    float mv = mean(v), mi = mean(i);
    for (uint32_t k = 0; k < DIODE_N; k++) { v[k] -= mv; i[k] -= mi; }
    diode_eval(d, v, i);
    again();
    return true;
}

static struct { float full, on; bool state; uint8_t n; } ct;
void cont_start(float ohm)
{
    const sig_step_t cur = { 0, 0 };
    ct.full = 0.962f * 913 * RF; ct.on = ohm; ct.state = false; ct.n = 0;
    sig_start(F_1K, 913, 0);
    sig_run(&cur, 1, 1, 0);
    sig_hold(4);
}
bool cont_step(bool *on, float *ohm)
{
    sig_block_t b;
    if (!sig_block(&b)) return false;
    float re = (float)b.re, im = (float)b.im, a = sqrtf(re * re + im * im) * 2 / ((float)SIG_SCALE * SIG_HALF);
    float r = a > 0.5f ? ct.full / a - RO : 1e6f;
    if (r < 0) r = 0;
    bool want = r < (ct.state ? 1.2f * ct.on : ct.on);
    if (want == ct.state) ct.n = 0; else if (++ct.n >= 2) { ct.state = want; ct.n = 0; }
    *on = ct.state; *ohm = r;
    return true;
}
