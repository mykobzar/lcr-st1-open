#include "show.h"
#include "derive.h"
#include "clock.h"
#include "fmt.h"
#include <string.h>
#define OHM "\xCE\xA9"
#define DEG "\xC2\xB0"

static float ten(int e) { float x = 1; for (; e > 0; e--) x *= 10; for (; e < 0; e++) x /= 10; return x; }
static int decade(float v) { int e = 0; while (v >= 10 && e < 15) { v /= 10; e++; } while (v < 1 && e > -18) { v *= 10; e--; } return e; }

/* four digits; the step changes only when the value leaves 950..9999 counts, and is never finer than 10^low */
static bool calm(calm_t *c, float v, float unsure, int low, uint32_t ms, int32_t *counts, uint8_t *grey)
{
    float x = c->on ? v / ten(c->dec) : 0;
    if (!c->on || c->low != low || x > 9999.4f || (x < 950 && c->dec > low)) {
        int d = decade(v) - 3;
        if (v / ten(d) > 9999.4f) d++;
        if (d < low) d = low;
        if (!c->on || d != c->dec || c->low != low) { fn_calm_init(&c->calm); c->dec = (int8_t)d; c->low = (int8_t)low; c->on = true; }
        x = v / ten(d);
    }
    bool now = fn_calm_feed(&c->calm, ms, (int32_t)(x + 0.5f));
    float u = 2 * unsure / ten(c->dec);
    *counts = c->calm.shown;
    *grey = u >= 100 ? 2 : u >= 10 ? 1 : 0;
    if (c->calm.grey > *grey) *grey = c->calm.grey;
    return now;
}

/* a helper value: n digits */
static void eng(lcr_sec *s, const char *label, float v, uint8_t nd, const char *base, float floor_)
{
    *s = (lcr_sec){ .label = label, .kind = S_ENG, .nd = nd, .base = base };
    if (!(v < 1e9f)) { s->mant = -1; s->e10 = 127; return; }
    if (v < floor_) v = 0;
    if (v <= 0) return;
    int e = decade(v) - nd + 1;
    float m = v / ten(e);
    if (m >= ten(nd) - 0.5f) { m /= 10; e++; }
    s->mant = (int32_t)(m + 0.5f); s->e10 = (int8_t)e;
}
static void ratio(lcr_sec *s, const char *label, float v)          /* D and Q: 0.0012, 1.234, 56.7 */
{
    int frac = v < 1 ? 4 : v < 10 ? 3 : v < 100 ? 2 : 1;
    if (v < 0) v = 0;
    *s = (lcr_sec){ .label = label, .kind = S_FIX, .ints = v < 100 ? (v < 10 ? 1 : 2) : 3, .frac = (uint8_t)frac, .unit = "" };
    s->counts = v < 999.9f ? (int32_t)(v * ten(frac) + 0.5f) : 99999;
}

void show_reset(show_t *s) { memset(s, 0, sizeof *s); s->open = true; }

bool show_is_open(const meas_t *m)                  /* the stray left after the correction is far below 1 pF */
{
    return m->quality & Q_OPEN || cmag(m->z) > (m->freq == F_10K ? 3e7f : 6e7f);
}

uint32_t show_best_freq(const meas_t *m)
{
    if (cmag(m->z) < 5 * m->ez || cmag(m->z) < 0.01f) return F_1K;       /* closed jaws */
    float z = cmag(m->z), w = 6.28318531f * (float)sig_freq[m->freq].hz, x = m->z.im;
    if (x < 0 && -x > 0.36f * z) { float c = 1 / (w * -x); return c < 1.6e-9f ? F_10K : c > 16e-6f ? F_100 : F_1K; }
    if (x > 0 && x > 0.17f * z) { float l = x / w; return l < 1.6e-3f ? F_10K : l > 1.6f ? F_100 : F_1K; }
    return F_1K;
}

static void nothing(show_t *s, lcr_view *v, uint32_t mode)
{
    static const char *const unit[] = { OHM, OHM, "F", "H" }, *const lab[] = { 0, "Rs", "Cs", "Ls" };
    show_reset(s);
    v->kind = V_NONE; v->nd = 4; v->base = unit[mode]; v->label = lab[mode]; v->settled = 0; v->grey = 0;
    memset(v->sec, 0, sizeof v->sec);
}

bool show_meas(show_t *s, lcr_view *v, const meas_t *m, uint32_t mode, uint32_t model, uint32_t ms)
{
    static const char *const lab[2][4] = { { 0, "Rs", "Cs", "Ls" }, { 0, "Rp", "Cp", "Lp" } };
    if (show_is_open(m)) { bool was = !s->open || v->word != W_OPEN || v->kind != V_NONE; nothing(s, v, mode); v->word = W_OPEN; return was; }
    derived_t d;
    float hz = (float)sig_freq[m->freq].hz * clock_ratio(), th;
    derive(&d, m->z, hz);
    th = fabsf(d.theta_deg);
    uint8_t q = s->quantity;
    if (mode != M_AUTO) q = (uint8_t)(mode == M_R ? QU_R : mode == M_C ? QU_C : QU_L);
    else if (d.z < 5 * m->ez || d.z < 0.005f) q = QU_R;             /* closed jaws: the angle says nothing */
    else {
        if (q == QU_NONE) q = th > 45 ? QU_C : QU_R;
        if (q == QU_R ? th > 50 : th < 40) q = q == QU_R ? QU_C : QU_R;
        if (q != QU_R) q = d.xs < 0 ? QU_C : QU_L;
    }
    uint8_t par = model == 0 ? (s->parallel ? d.z > 700 : d.z > 1400) : model == 2;
    if (q != s->quantity || par != s->parallel || s->open) { s->main.on = false; s->same = 0; }
    s->quantity = q; s->parallel = par; s->open = false; s->value = 0;
    v->word = m->quality & Q_OVERLOAD ? W_RANGE : W_NONE;
    v->label = lab[par][q];
    /* error of the shown quantity from the error of z */
    float val, rel, un; int low;
    if (q == QU_R) { val = par ? d.rp : d.rs; v->base = OHM; low = -4; rel = m->ez / d.z * (par ? d.z / fmaxf(d.rs, 1e-9f) : 1); un = par ? val * rel : m->ez; }
    else {
        bool c = q == QU_C;
        val = c ? (par ? d.cp : d.cs) : par ? d.lp : d.ls;
        v->base = c ? "F" : "H"; low = c ? -14 : -9;
        un = val * m->ez / fmaxf(fabsf(d.xs), 1e-9f);
        /* the wrong kind of part, or no reactance to speak of */
        if (!(val > 0) || !(val < (c ? 1 : 1e4f)) || fabsf(d.xs) < 3 * m->ez) { s->main.on = false; v->kind = V_OL; v->nd = 4; v->settled = 0; memset(v->sec, 0, sizeof v->sec); return true; }
    }
    if (val < 0) val = 0;
    if (!(val < 1e9f)) val = 1e9f;
    s->value = val;
    int32_t n; uint8_t grey;
    bool now = calm(&s->main, val, un, low, ms, &n, &grey);
    if (!now) return false;
    v->nd = 4; v->grey = grey; v->kind = V_NUM; v->mant = n; v->e10 = s->main.dec;
    if (s->main.dec == low && n < 1000) {           /* small values keep a fixed point: 6.7 mohm, 0.57 pF, 12 nH */
        v->kind = V_FIX; v->base = q == QU_R ? "m" OHM : q == QU_C ? "pF" : "nH"; v->e10 = q == QU_R ? 1 : q == QU_C ? 2 : 0;
    }
    int32_t df = n - s->last; s->last = n;
    if (s->same < 9 && (df < 0 ? -df : df) <= 2 + n / 2000 && !grey) s->same++; else if (grey == 2 || (df < 0 ? -df : df) > 5 + n / 500) s->same = 0;
    v->settled = s->same >= 2;
    if (q == QU_R) {
        if (d.z < 5 * m->ez || d.z < 0.005f || th > 99) v->sec[0] = (lcr_sec){ .label = "Ph", .kind = S_ENG, .sign = 1, .nd = 2, .mant = -1, .e10 = 127, .base = DEG };
        else v->sec[0] = (lcr_sec){ .label = "Ph", .kind = S_FIX, .counts = (int32_t)(d.theta_deg * 10 + (d.theta_deg < 0 ? -0.5f : 0.5f)), .ints = 2, .frac = 1, .sign = 1, .unit = DEG };
        eng(&v->sec[1], "X", fabsf(d.xs), 3, OHM, m->ez + 1e-4f);
    } else if (q == QU_C) { ratio(&v->sec[0], "D", d.d); eng(&v->sec[1], "ESR", d.rs, 3, OHM, m->ez + 1e-4f); }
    else { ratio(&v->sec[0], "Q", d.rs > 0 ? d.q : 1000); eng(&v->sec[1], "Rs", d.rs, 3, OHM, m->ez + 1e-4f); }
    return true;
}

uint32_t show_compare(const show_t *s, lcr_view *v, const cmp_t *c, uint32_t tol)
{
    static const char *const base[] = { "", OHM, "F", "H" };
    memset(v->sec, 0, sizeof v->sec);
    eng(&v->sec[1], "of", c->ref, 4, base[c->q], 0);
    if (s->open || !(s->value > 0)) return W_NONE;
    if (s->quantity != c->q) { v->sec[0] = (lcr_sec){ .kind = S_TEXT, .text = "Other" }; return v->settled ? W_FAIL : W_NONE; }      /* another kind of part */
    v->sec[0] = (lcr_sec){ .kind = S_FIX, .ints = 2, .frac = 1, .sign = 2, .unit = "%" };
    float d = (s->value / c->ref - 1) * 100, a = fabsf(d);
    if (a < 9.995f) { v->sec[0].ints = 1; v->sec[0].frac = 2; }
    if (a >= 99.9f) v->sec[0] = (lcr_sec){ .kind = S_TEXT, .text = d > 0 ? "> +99 %" : "\xE2\x88\x92" "100 %" };
    else v->sec[0].counts = (int32_t)(d * (a < 9.995f ? 100 : 10) + (d < 0 ? -0.5f : 0.5f));
    return !v->settled ? W_NONE : a <= (float)tol ? W_PASS : W_FAIL;
}

static int32_t mv(float x) { return x > 0 ? (int32_t)(x + 0.5f) : 0; }
void show_diode(lcr_view *v, const diode_t *d)
{
    memset(v->sec, 0, sizeof v->sec);
    v->label = "Vf"; v->base = "V"; v->nd = 4; v->e10 = 3; v->grey = 0; v->word = W_NONE; v->settled = 0; v->kind = V_NONE;
    if (d->kind == DIODE_NONE) { v->word = W_OPEN; return; }
    if (d->kind == DIODE_BOTH) { v->sec[1] = (lcr_sec){ .kind = S_TEXT, .text = "Not a diode" }; return; }
    v->sec[0] = (lcr_sec){ .label = "Dir", .kind = S_TEXT, .text = d->pol > 0 ? "+" : "\xE2\x88\x92" };
    if (d->mv[1] == d->mv[1]) { v->kind = V_FIX; v->mant = mv(d->mv[1]); v->settled = 1; }           /* at 1 mA */
    if (d->mv[2] == d->mv[2]) v->sec[1] = (lcr_sec){ .label = "3 mA", .kind = S_FIX, .counts = mv(d->mv[2]), .ints = 1, .frac = 3, .unit = "V" };
    else if (d->mv[0] == d->mv[0]) v->sec[1] = (lcr_sec){ .label = "0.3 mA", .kind = S_FIX, .counts = mv(d->mv[0]), .ints = 1, .frac = 3, .unit = "V" };
}

bool show_cont(show_t *s, lcr_view *v, bool on, float ohm, uint32_t limit, uint32_t ms)
{
    int32_t n; uint8_t grey;
    v->label = "R"; v->base = OHM; v->nd = 4; v->settled = 0; v->grey = 0; v->sec[0].kind = S_NONE;
    v->sec[1] = (lcr_sec){ .label = "Beep", .kind = S_TEXT, .text = limit == 10 ? "< 10 " OHM : limit == 30 ? "< 30 " OHM : "< 100 " OHM };
    bool ch = (v->word == W_BEEP) != on;
    v->word = on ? W_BEEP : W_NONE;
    if (!(ohm < 999)) { ch |= v->kind != V_OL; v->kind = V_OL; s->main.on = false; return ch; }
    float x = ohm > 0 ? ohm : 0;
    if (!s->main.on) { fn_calm_init(&s->main.calm); s->main.on = true; ch = true; }
    if (fn_calm_feed(&s->main.calm, ms, (int32_t)(x * 10 + 0.5f))) ch = true;
    n = s->main.calm.shown; grey = 0;
    v->kind = V_FIX; v->mant = n; v->e10 = 1; v->grey = grey;
    return ch;
}
