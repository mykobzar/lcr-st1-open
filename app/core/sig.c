#include "sig.h"
#include <math.h>
#include <string.h>

/* The DAC images (N±1)·f must not fold onto the fundamental: ns does not divide dac_n. */
const sig_freq_t sig_freq[F_N] = {
    { 100, 960, 500, 125, 3840 }, { 1000, 480, 100, 125, 384 }, { 10000, 96, 50, 75, 64 },
};
sig_set_t sig_set;
uint16_t sig_cap[SIG_CAP];
struct sig_capinfo sig_capinfo;

static uint16_t dac_tab[SIG_DAC_MAX];
static int16_t sin_tab[SIG_BUF + SIG_BUF / 4] __attribute__((aligned(4)));      /* a quarter period more: cos(i) = sin(i + ns/4) */
static uint32_t ns;

#define QUEUE 128
static sig_block_t queue[QUEUE];
static volatile uint32_t q_head, q_tail, lost_n, drop_n;
static sig_step_t steps[SIG_STEPS], path;
static volatile uint8_t run;
static uint32_t n_steps, at, take, skip_n, skip, seq;
static sig_block_t cur;                             /* min and max start at 0xFFFF and 0 */

static struct { volatile uint8_t armed, done; uint32_t halves, got, sw_after, skip; bool sw; sig_step_t to; } cap;

static void set_path(sig_step_t s) { path = s; hal_sig_pga(s.ch, s.gain); }
static bool same(sig_step_t a, sig_step_t b) { return a.ch == b.ch && a.gain == b.gain; }

static void begin(void)
{
    memset(&cur, 0, sizeof cur);
    cur.min = 0xFFFF;
    cur.set = path;
    cur.seq = seq;
}

/* Two samples per step with the DSP instructions of the Cortex-M4; plain C on the PC, the same integers. n is even. */
#ifdef __ARM_FEATURE_DSP
#include <arm_acle.h>
typedef uint32_t pair_t __attribute__((may_alias));
static int64_t dot(const uint16_t *x, const int16_t *t, uint32_t n)
{
    const pair_t *a = (const pair_t *)x, *b = (const pair_t *)t, *e = a + n / 2;
    int64_t r = 0;
    while (a < e) { r = __smlald((int16x2_t)*a++, (int16x2_t)*b++, r); }
    return r;
}
static void level(const uint16_t *x, uint32_t n)
{
    const pair_t *a = (const pair_t *)x, *e = a + n / 2;
    uint32_t lo = cur.min * 0x10001u, hi = cur.max * 0x10001u, sx = 0;
    uint64_t xx = 0;
    while (a < e) {
        int32_t part = 0;
        for (const pair_t *q = e - a > 32 ? a + 32 : e; a < q; ) {     /* 64 squares of 12 bits fit 31 bits */
            uint32_t v = *a++;
            part = __smlad((int16x2_t)v, (int16x2_t)v, part);
            sx += (v & 0xFFFF) + (v >> 16);
            (void)__usub16(v, hi); hi = (uint32_t)__sel((uint8x4_t)v, (uint8x4_t)hi);
            (void)__usub16(lo, v); lo = (uint32_t)__sel((uint8x4_t)v, (uint8x4_t)lo);
        }
        xx += (uint32_t)part;
    }
    cur.sx += sx; cur.sxx += xx;
    cur.min = (uint16_t)((lo & 0xFFFF) < lo >> 16 ? lo : lo >> 16);
    cur.max = (uint16_t)((hi & 0xFFFF) > hi >> 16 ? hi : hi >> 16);
}
#else
static int64_t dot(const uint16_t *x, const int16_t *t, uint32_t n)
{
    int64_t r = 0;
    while (n--) r += (int32_t)*x++ * *t++;
    return r;
}
static void level(const uint16_t *x, uint32_t n)
{
    for (; n--; x++) {
        cur.sx += *x; cur.sxx += (uint32_t)*x * *x;
        if (*x < cur.min) cur.min = *x;
        if (*x > cur.max) cur.max = *x;
    }
}
#endif

static volatile uint32_t flip_at;
static volatile bool neg;                          /* the generator runs with the opposite sign */

static void add_half(const uint16_t *x, uint32_t which)
{
    uint32_t p = which ? SIG_HALF % ns : 0;
    if (!cur.halves) cur.first = (uint8_t)which;
    level(x, SIG_HALF);
    for (uint32_t left = SIG_HALF; left; p = 0) {
        uint32_t n = ns - p < left ? ns - p : left;
        cur.re += dot(x, sin_tab + p + ns / 4, n);
        cur.im -= dot(x, sin_tab + p, n);
        x += n; left -= n;
    }
    cur.halves++;
}

/* The end of a buffer half is a zero crossing of the 100 Hz sine.  The table is rewritten from the point being played now, about 50 times
 * faster than the DMA reads it: no jump, only the slope changes.  The inputs are AC coupled (7 ms): 70 ms to settle. */
#define FLIP_SKIP 14
static void flip(uint32_t which)
{
    uint32_t n = sig_freq[F_100].dac_n, p = which ? 0 : n / 2;
    for (uint32_t i = 0; i < n; i++) { dac_tab[p] = (uint16_t)(4096 - dac_tab[p]); if (++p == n) p = 0; }
    neg = !neg;
}

static void push(void)
{
    uint32_t n = (q_head + 1) % QUEUE;
    if (n == q_tail) { drop_n++; return; }
    queue[q_head] = cur;
    __asm__ volatile("" ::: "memory");
    q_head = n;
}

void sig_half(const uint16_t *half, uint32_t which, bool lost)
{
    if (lost) lost_n++;
    if (cap.armed && cap.skip) cap.skip--;
    else if (cap.armed) {
        if (!cap.got) { sig_capinfo.first = (uint8_t)which; sig_capinfo.lost = 0; }
        sig_capinfo.lost += lost;
        memcpy(sig_cap + cap.got * SIG_HALF, half, SIG_HALF * 2);
        cap.got++;
        if (cap.sw && cap.got == cap.sw_after) {
            sig_capinfo.sw_from = (uint16_t)hal_sig_pos();
            set_path(cap.to);
            sig_capinfo.sw_to = (uint16_t)hal_sig_pos();
        }
        if (cap.got == cap.halves) { cap.armed = 0; cap.done = 1; }
    }
    if (!run) return;
    if (lost) { begin(); if (skip < 1) skip = 1; }  /* the block starts again */
    if (skip) { skip--; return; }
    add_half(half, which);
    if (cur.halves < take) return;
    if (neg) { cur.re = -cur.re; cur.im = -cur.im; }
    push();
    seq++;
    at = (at + 1) % n_steps;
    if (!same(steps[at], path)) { set_path(steps[at]); skip = skip_n; }
    if (flip_at && at == flip_at) { flip(which); skip = FLIP_SKIP; }
    begin();
}

void sig_flip(uint32_t k) { flip_at = ns == 2 * SIG_HALF ? k : 0; }
void sig_stop(void) { run = 0; cap.armed = 0; }
sig_step_t sig_path(void) { return path; }
void sig_pga(sig_step_t s) { sig_stop(); set_path(s); }
uint32_t sig_lost(void) { return lost_n; }
uint32_t sig_dropped(void) { return drop_n; }

void sig_start(uint32_t freq, uint32_t amp, uint32_t range)
{
    const sig_freq_t *f = &sig_freq[freq];
    sig_stop();
    static uint16_t tab[SIG_DAC_MAX];               /* made aside: the old sine runs until the restart */
    for (uint32_t i = 0; i < f->dac_n; i++) tab[i] = (uint16_t)(2048 + lrintf((float)amp * sinf(6.28318531f * (float)i / (float)f->dac_n)));
    hal_wdt_feed();
    uint32_t m = hal_lock();
    memcpy(dac_tab, tab, sizeof dac_tab);
    neg = false; flip_at = 0;
    hal_unlock(m);
    if (ns != f->ns) {
        ns = f->ns;
        for (uint32_t i = 0; i < ns + ns / 4; i++) sin_tab[i] = (int16_t)lrintf(SIG_SCALE * sinf(6.28318531f * (float)i / (float)ns));
    }
    hal_wdt_feed();
    sig_set = (sig_set_t){ (uint8_t)freq, (uint8_t)range, (uint16_t)amp };
    hal_sig_range(range);
    hal_sig_start(f->adc_ticks, f->dac_ticks, dac_tab, f->dac_n);
}

void sig_run(const sig_step_t *s, uint32_t n, uint32_t halves, uint32_t skip_halves)
{
    sig_stop();
    memcpy(steps, s, n * sizeof *s);
    flip_at = 0; n_steps = n; at = 0; take = halves; skip_n = skip_halves; skip = skip_halves + 1; seq = 0;   /* +1: the half now being filled */
    q_tail = q_head; lost_n = drop_n = 0;
    uint32_t m = hal_lock();
    set_path(s[0]);
    begin();
    run = 1;
    hal_unlock(m);
}

void sig_hold(uint32_t halves) { uint32_t m = hal_lock(); skip += halves; hal_unlock(m); }

bool sig_block(sig_block_t *b)
{
    if (q_tail == q_head) return false;
    *b = queue[q_tail];
    q_tail = (q_tail + 1) % QUEUE;
    return true;
}

bool sig_capture(uint32_t halves, const sig_step_t *sw, uint32_t sw_after)
{
    if (!halves || halves > SIG_CAP_HALVES) return false;
    sig_stop();
    cap.got = 0; cap.halves = halves; cap.sw = sw != 0; cap.sw_after = sw_after; cap.done = 0;
    if (sw) cap.to = *sw;
    sig_capinfo.sw_from = sig_capinfo.sw_to = 0;
    cap.skip = 1;                                   /* the half being filled now may hold the last switch */
    cap.armed = 1;
    return true;
}
bool sig_captured(void) { return cap.done; }
