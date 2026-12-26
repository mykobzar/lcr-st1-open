#include "calib.h"

void cal_nominal(cal_t *c)
{
    for (int f = 0; f < F_N; f++) {
        cal_freq_t *q = &c->f[f];
        for (int k = 0; k < 8; k++) q->g[0][k] = q->g[1][k] = cf_((float)(1 << k), 0);
        q->k[0] = cf_(100, 0); q->k[1] = cf_(10000, 0); q->zs = q->yo = q->bend = cf_(0, 0);
    }
    c->level = 0;
}

cf cal_unbend(const cal_freq_t *c, cf m, float v)
{
    float n = cmag(m), i = n > 0 ? v / n : 0;
    return cmul(m, cdiv(cadd(cf_(1, 0), cscale(c->bend, i)), cadd(cf_(1, 0), cscale(c->bend, v))));
}

cf cal_z(const cal_freq_t *c, uint32_t range, cf m)
{
    cf d = csub(cmul(c->k[range], m), c->zs);
    return cdiv(d, csub(cf_(1, 0), cmul(d, c->yo)));
}

static cf inv(cf a) { return cdiv(cf_(1, 0), a); }

bool cal_solve(cal_freq_t *c, const cal_raw_t *r, float r100, float r10k, const cf *yo_known)
{
    cf k0 = cf_(100, 0), k1 = cf_(10000, 0), zs = cf_(0, 0), yo = yo_known ? *yo_known : cf_(0, 0);
    if (!(cnorm(r->open1) > 0) || !(cnorm(r->r100_0) > 0) || !(cnorm(r->r10k_1) > 0)) return false;
    for (int i = 0; i < 6; i++) {                   /* each unknown is small beside the part it is taken from: converges at once */
        cf y100 = cadd(cf_(1 / r100, 0), yo);
        k0 = cdiv(cadd(inv(y100), zs), r->r100_0);
        zs = cmul(k0, r->short0);
        if (r10k > 0) k1 = cdiv(cadd(inv(cadd(cf_(1 / r10k, 0), yo)), zs), r->r10k_1);
        else {                                      /* same part on both ranges; its angle is taken as zero, its value from range 0 */
            cf y = csub(inv(csub(cmul(k0, r->r10k_0), zs)), yo);
            k1 = cdiv(cadd(inv(cadd(cf_(cmag(y), 0), yo)), zs), r->r10k_1);
        }
        if (!yo_known) yo = inv(csub(cmul(k1, r->open1), zs));
    }
    if (fabsf(cmag(k0) / 100 - 1) > 0.05f || fabsf(cmag(k1) / 10000 - 1) > 0.05f || cmag(zs) > 0.5f || cmag(yo) > 1e-6f) return false;
    if (fabsf(k0.im) > 0.06f * k0.re || fabsf(k1.im) > 0.06f * k1.re) return false;
    c->bend = cf_(0, 0);
    c->k[0] = k0; c->k[1] = k1; c->zs = zs; c->yo = yo;
    return true;
}
