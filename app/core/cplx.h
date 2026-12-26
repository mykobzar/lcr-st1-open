/* Complex numbers in single precision, without <complex.h>. */
#ifndef CPLX_H
#define CPLX_H
#include <math.h>
typedef struct { float re, im; } cf;
static inline cf cf_(float re, float im) { return (cf){ re, im }; }
static inline cf cadd(cf a, cf b) { return cf_(a.re + b.re, a.im + b.im); }
static inline cf csub(cf a, cf b) { return cf_(a.re - b.re, a.im - b.im); }
static inline cf cmul(cf a, cf b) { return cf_(a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re); }
static inline cf cscale(cf a, float k) { return cf_(a.re * k, a.im * k); }
static inline float cnorm(cf a) { return a.re * a.re + a.im * a.im; }
static inline float cmag(cf a) { return hypotf(a.re, a.im); }
static inline cf cdiv(cf a, cf b)                   /* b = 0 gives 0: the caller tests the magnitude before */
{
    float n = cnorm(b);
    return n > 0 ? cf_((a.re * b.re + a.im * b.im) / n, (a.im * b.re - a.re * b.im) / n) : cf_(0, 0);
}
#endif
