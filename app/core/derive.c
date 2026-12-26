#include "derive.h"
static float div0(float a, float b) { return b != 0 ? a / b : (a < 0 ? -INFINITY : INFINITY); }
void derive(derived_t *o, cf z, float hz)
{
    float w = 6.28318531f * hz, n = cnorm(z);
    o->z = cmag(z); o->theta_deg = atan2f(z.im, z.re) * 57.2957795f; o->rs = z.re; o->xs = z.im;
    o->rp = div0(n, z.re); o->cs = div0(-1, w * z.im); o->ls = z.im / w;
    o->cp = n > 0 ? -z.im / (w * n) : 0; o->lp = div0(n, w * z.im);
    o->d = div0(z.re, fabsf(z.im)); o->q = div0(fabsf(z.im), z.re);
}
