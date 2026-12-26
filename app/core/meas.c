#include "meas.h"
#include <string.h>

/* open jaws give 0.939, 0.962 and 0.504 ADC codes per DAC code; 0.5 V RMS = 878 codes stays below the level where the
 * output bends (clean at DAC 1000, bent at 1500) */
const uint16_t meas_amp[F_N][LEVEL_N] = { { 561, 935 }, { 548, 913 }, { 1044, 1740 } };

#define TOP 1500.0f                                 /* wanted largest amplitude in codes; the rails are 2040 away */
#define RAIL_LO 60
#define RAIL_HI 4030
#define Z_UP 9000.0f                                /* to the 10 kohm range above this, back below Z_DOWN */
#define Z_DOWN 6800.0f                              /* the 10 kohm amplifier is full at about 5 kohm */
/* halves after a start or a range change.  The inputs are AC coupled (7 ms) and a slow decay leaks into 100 Hz: 70 ms there, else 40 (24) */
#define SETTLE(f) ((f) == F_100 ? 14u : 8u)

static const cal_t *cal;
static struct { uint8_t freq, groups, range, gv, gi; int8_t force; uint16_t amp; } s;
static cf blk[8], zg[MEAS_GROUPS], vs[MEAS_GROUPS], is[MEAS_GROUPS];
static uint32_t nb, ng, blocks, ranging, moves, seq;
static bool have, overload, active;
static meas_t out;

static cf phasor(const sig_block_t *b)
{
    float k = 2.0f / ((float)SIG_SCALE * (float)(b->halves * SIG_HALF));
    return cf_((float)b->re * k, (float)b->im * k);
}

static void run(uint32_t settle)
{
    const sig_step_t v = { CH_V, s.gv }, i = { CH_I, s.gi }, q[8] = { v, i, i, v, v, i, i, v };
    /* small current at 100 Hz: the mains is in the way, every group is taken with both signs of the generator */
    blocks = s.freq == F_100 && s.gi >= 4 ? 8 : 4;
    sig_run(q, blocks, 2, 1);
    if (blocks == 8) sig_flip(4);
    if (settle) sig_hold(settle);
    nb = ng = 0; active = true;
}

void meas_init(const cal_t *c) { cal = c; s.force = -1; }

void meas_set(uint32_t freq, uint32_t amp, uint32_t groups)
{
    if (s.force >= 0) s.range = (uint8_t)s.force;
    s.freq = (uint8_t)freq; s.amp = (uint16_t)amp; s.groups = (uint8_t)(groups < 4 ? 4 : groups > MEAS_GROUPS ? MEAS_GROUPS : groups);
    s.gv = s.gi = 0; ranging = moves = 0; have = false;
    sig_start(freq, amp, s.range);
    run(SETTLE(s.freq));
}
void meas_force_range(int r) { s.force = (int8_t)r; }
uint32_t meas_ranging(void) { return ranging; }

/* best gain for a signal of amplitude a at gain 1; the noise of the present gain must not make it climb and fall */
static uint8_t gain_for(float a, uint8_t now)
{
    uint8_t g = 0;
    while (g < 7 && a * (float)(2u << g) < TOP) g++;
    return g == now + 1 && a * (float)(1u << g) > 0.85f * TOP ? now : g;
}

/* looks at one block: clipped, or far from the best gain?  true = the settings changed */
static bool steer(const sig_block_t *b, cf p)
{
    bool v = b->set.ch == CH_V, clip = b->min < RAIL_LO || b->max > RAIL_HI;
    uint8_t *g = v ? &s.gv : &s.gi, old = *g;
    if (clip) {
        if (old) *g = old > 3 ? (uint8_t)(old - 3) : 0;
        else if (!v && s.range == 1 && s.force < 0) {   /* the 10 kohm amplifier is full */
            s.range = 0; s.gi = s.gv = 0; hal_sig_range(0); sig_set.range = 0; run(SETTLE(s.freq)); ranging++; moves++;
            return true;
        } else { overload = true; return false; }
    } else *g = gain_for(cmag(p) / (float)(1u << old), old);
    if (*g == old) return false;
    if (++moves > 24) { *g = old; return false; }    /* a part that changes all the time still gets readings */
    ranging++;
    run(0);
    return true;
}

static float median(float *a, uint32_t n)
{
    for (uint32_t i = 1; i < n; i++) { float x = a[i]; uint32_t j = i; for (; j && a[j - 1] > x; j--) a[j] = a[j - 1]; a[j] = x; }
    return n & 1 ? a[n / 2] : 0.5f * (a[n / 2 - 1] + a[n / 2]);
}

static void finish(void)
{
    static float t[MEAS_GROUPS];
    cf sv = cf_(0, 0), si = cf_(0, 0), c;
    uint32_t kept = 0;
    float lim, var = 0;
    for (uint32_t i = 0; i < ng; i++) t[i] = zg[i].re;
    c.re = median(t, ng);
    for (uint32_t i = 0; i < ng; i++) t[i] = zg[i].im;
    c.im = median(t, ng);
    for (uint32_t i = 0; i < ng; i++) t[i] = cmag(csub(zg[i], c));
    lim = ng >= 6 ? 6.0f * median(t, ng) + 1e-6f * cmag(c) : INFINITY;
    for (uint32_t i = 0; i < ng; i++) if (cmag(csub(zg[i], c)) <= lim) { sv = cadd(sv, vs[i]); si = cadd(si, is[i]); kept++; }
    memset(&out, 0, sizeof out);
    out.m = cdiv(sv, si);
    for (uint32_t i = 0; i < ng; i++) if (cmag(csub(zg[i], c)) <= lim) var += cnorm(csub(zg[i], out.m));
    const cal_freq_t *q = &cal->f[s.freq];
    float mm = cmag(out.m), i1 = cmag(si) / (float)(2 * kept);
    /* few groups: widened to the standard deviation of Student's t, so that 2 se keeps its meaning */
    out.se = kept > 3 && mm > 0 ? sqrtf(var / (float)(kept * (kept - 3))) / mm : 1;
    out.v = cmag(sv) / (float)(2 * kept);
    cf mu = cal_unbend(q, out.m, out.v);
    out.z = cal_z(q, s.range, mu);
    cf d = csub(cmul(q->k[s.range], mu), q->zs);             /* Z = D / (1 - D Yo), so dZ = dD |Z / D|^2 */
    out.ez = cnorm(d) > 0 ? out.se * cmag(q->k[s.range]) * mm * cnorm(out.z) / cnorm(d) : INFINITY;
    out.freq = s.freq; out.range = s.range; out.gv = s.gv; out.gi = s.gi; out.groups = (uint8_t)ng; out.kept = (uint8_t)kept; out.seq = ++seq;
    if (!cal->level) out.quality |= Q_BASIC;
    if (overload) out.quality |= Q_OVERLOAD;
    if (kept < ng) out.quality |= Q_DROPPED;
    if (sig_lost()) out.quality |= Q_LOST;
    /* open: what is left after the stray is below its own uncertainty, or the current is below 0.002 codes */
    cf y = csub(cdiv(cf_(1, 0), csub(cmul(q->k[s.range], mu), q->zs)), q->yo);
    float y1 = cmag(q->k[s.range]) * mm;
    if (s.range == 1 && (i1 < 0.002f || cmag(y) < 4 * out.se / y1 + 3e-10f)) out.quality |= Q_OPEN;
    if (!(out.quality & Q_OPEN) && !(out.ez <= 0.003f * cmag(out.z) + 0.0005f)) out.quality |= Q_NOISY;
    have = true; overload = false; moves = 0;
}

void meas_step(void)
{
    sig_block_t b;
    while (active && sig_block(&b)) {
        cf p = phasor(&b);
        if (steer(&b, p)) return;                   /* sig_run dropped the queue */
        blk[nb++] = cmul(p, cdiv(cf_(1, 0), cal->f[s.freq].g[b.set.ch][b.set.gain]));
        if (nb < blocks) continue;
        nb = 0;
        if (blocks == 8) for (uint32_t k = 0; k < 4; k++) blk[k] = cscale(cadd(blk[k], blk[k + 4]), 0.5f);
        vs[ng] = cadd(blk[0], blk[3]); is[ng] = cadd(blk[1], blk[2]); zg[ng] = cdiv(vs[ng], is[ng]);
        if (ng == 0 && s.force < 0) {
            float z = cmag(cal->f[s.freq].k[s.range]) * cmag(zg[0]);
            uint32_t want = cnorm(is[0]) > 0 ? z > (s.range ? Z_DOWN : Z_UP) : 1;
            if (want != s.range && moves < 24) {
                s.range = (uint8_t)want; s.gi = 0; hal_sig_range(want); sig_set.range = (uint8_t)want; ranging++; moves++; run(SETTLE(s.freq));
                return;
            }
        }
        if (++ng >= (blocks == 8 && s.groups > 8 ? s.groups / 2u : s.groups)) { finish(); ng = 0; }
    }
}

bool meas_result(meas_t *r)
{
    if (!have) return false;
    *r = out; have = false; ranging = 0;
    return true;
}

/* ---- gain factors: neighbours k and k+1 on one steady signal, order k+1 k k k+1 ---- */
static struct { uint8_t f, ch, k, n; cf hi, lo, g[8]; bool run, bad; } gs;
#define GAIN_BLOCKS 40

static void gains_next(void)
{
    static const float open_codes[F_N] = { 0.939f, 0.962f, 0.504f };
    float amp = 1450.0f / (open_codes[gs.f] * (float)(2u << gs.k));     /* closed jaws give the same number of codes in the I channel */
    const sig_step_t hi = { gs.ch, (uint8_t)(gs.k + 1) }, lo = { gs.ch, gs.k }, q[4] = { hi, lo, lo, hi };
    sig_start(gs.f, (uint32_t)(amp + 0.5f) > 2047 ? 2047 : (uint32_t)(amp + 0.5f), gs.ch == CH_V);
    sig_run(q, 4, 2, 1);
    sig_hold(SETTLE(gs.f));
    gs.n = 0; gs.hi = gs.lo = cf_(0, 0);
}

void meas_gains_start(uint32_t freq, uint32_t ch)
{
    memset(&gs, 0, sizeof gs);
    active = false;
    gs.f = (uint8_t)freq; gs.ch = (uint8_t)ch; gs.g[0] = cf_(1, 0); gs.run = true;
    gains_next();
}

bool meas_gains_step(cf *g, bool *ok)
{
    sig_block_t b;
    while (gs.run && sig_block(&b)) {
        if (b.min < RAIL_LO || b.max > RAIL_HI) gs.bad = true;
        if (b.set.gain == gs.k) gs.lo = cadd(gs.lo, phasor(&b)); else gs.hi = cadd(gs.hi, phasor(&b));
        if (++gs.n < GAIN_BLOCKS) continue;
        cf r = cdiv(gs.hi, gs.lo);
        float a = cmag(gs.hi) / (GAIN_BLOCKS / 2);
        if (a < 900 || a > 1950 || fabsf(r.re - 2) > 0.03f || fabsf(r.im) > 0.06f) gs.bad = true;     /* the jaws are not as asked */
        gs.g[gs.k + 1] = cmul(gs.g[gs.k], r);
        if (gs.bad || ++gs.k == 7) { gs.run = false; sig_stop(); } else gains_next();
    }
    if (gs.run) return false;
    memcpy(g, gs.g, sizeof gs.g);
    *ok = !gs.bad;
    return true;
}
