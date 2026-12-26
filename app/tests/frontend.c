#include "frontend.h"
#include "hal.h"
#include "sig.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define PI 3.14159265358979323846
unit_t unit = { { 100.5, 100.5 }, { 100, 10050 }, { 300e-12, 3e-12 }, 0.03, 12e-9, 0.6e-12, 1, 0, { 0 }, 0.0002 };
double unit_part_r = -1, unit_part_l, unit_part_c;
static uint32_t ch, gain, range, old_ch, old_gain, half_no, adc_t = 125, dac_t = 100, dac_n = 480;
static double amp, jump;
static const uint16_t *dac; static bool was_neg;
static unsigned rs = 1;
static double u01(void) { rs = rs * 1664525u + 1013904223u; return ((rs >> 8) + 0.5) / 16777216.0; }
static double gauss(void) { static double k; static bool h; if (h) { h = false; return k; } double r = sqrt(-2 * log(u01())), a = 2 * PI * u01(); k = r * sin(a); h = true; return r * cos(a); }

void frontend_random(unsigned seed)                         /* another unit: tolerances of parts */
{
    rs = seed * 7919 + 1;
    for (int r = 0; r < 2; r++) { unit.ro[r] = 100.5 * (1 + 0.01 * gauss()); unit.rf[r] = (r ? 10000 : 100) * (1 + 0.004 * gauss()); unit.cf_[r] = (r ? 3e-12 : 300e-12) * (1 + 0.3 * gauss()); }
    unit.zs_r = 0.02 + 0.03 * u01(); unit.zs_l = 12e-9; unit.co = (0.3 + 0.8 * u01()) * 1e-12; unit.chan_db = 0.0003 * gauss();
    for (int k = 0; k < 8; k++) unit.g[k] = (1 << k) * (1 + (k ? 0.002 * gauss() : 0));
}
double complex part_z(double hz)
{
    if (unit_part_r < 0) return 1e13;
    double w = 2 * PI * hz;
    return unit_part_r + I * w * unit_part_l + (unit_part_c > 0 ? 1 / (I * w * unit_part_c) : 0);
}
static double hz(void) { return 48e6 / ((double)dac_t * dac_n); }

/* phasor at the ADC in codes, gain included; clip = overloaded current amplifier */
static double complex seen(uint32_t c, uint32_t g, double *limit)
{
    double f = hz(), w = 2 * PI * f, s = amp * (f > 5000 ? 0.5 : f > 500 ? 0.96 : 0.94);
    double complex z = 1 / (1 / part_z(f) + I * w * unit.co) + unit.zs_r + I * w * unit.zs_l;
    double complex i = s * cexp(I * (f > 5000 ? 0.08 : 1.4)) / (z + unit.ro[range]), zf = 1 / (1 / unit.rf[range] + I * w * unit.cf_[range]);
    double lag = f / 1e4 * (g >= 6 ? 0.012 * (g - 5) : 0.002 * g);        /* finite bandwidth of the high gains */
    double complex gg = (unit.g[g] ? unit.g[g] : (1 << g)) * cexp(-I * lag);
    *limit = c ? 1e9 : 1990;
    double complex x = c ? i * z : i * zf * (1 + unit.chan_db * (g > 0));
    if (f < 500) x *= 1 + (1e-3 - 6e-3 * I) / 860 * cabs(x);          /* coupling capacitors */
    return x * gg;
}
void hal_sig_start(uint32_t a, uint32_t d, const uint16_t *t, uint32_t n)
{
    uint16_t hi = 0; for (uint32_t k = 0; k < n; k++) if (t[k] > hi) hi = t[k];
    adc_t = a; dac_t = d; dac_n = n; amp = hi - 2048; half_no = 0; jump = 300; dac = t; was_neg = false;
}
void hal_sig_adc(uint32_t s, uint32_t d) { (void)s; (void)d; }
void hal_sig_pga(uint32_t c, uint32_t g) { ch = c; gain = g; }
void hal_sig_range(uint32_t r) { if (r != range) jump = 300; range = r; }
uint32_t hal_sig_pos(void) { return half_no & 1 ? 1930 : 10; }

void frontend_run(void)
{
    static const double dc[8] = { 2045, 2035, 2025, 2025, 2030, 2030, 2040, 2045 };
    static uint16_t x[SIG_HALF];
    uint32_t which = half_no & 1, c = ch, g = gain, ns = (uint32_t)(48e6 / adc_t / hz() + 0.5);
    static double now;                                      /* the mains runs on: 2nd harmonic, 100.05 Hz */
    double lim, lim0, f = hz(), dt = adc_t / 48e6;
    bool now_neg = dac[dac_n / 4] < 2048;               /* the generator changed its sign at the end of the half before */
    if (now_neg != was_neg) { was_neg = now_neg; jump += 0.2 * amp * (now_neg ? -1 : 1); }
    double sg = now_neg ? -1 : 1;
    double complex p = sg * seen(c, g, &lim), q = sg * seen(old_ch, old_gain, &lim0);
    double nz = unit.noise * hypot(2.1, (c ? 0.1 : 0.24) * (1 << g));
    double complex z = part_z(f);     /* a tone near 21 kHz comes in through the jaws: about 3 codes with closed jaws on the 10 kohm range */
    double tone = c ? 0 : unit.noise * 0.032 * unit.rf[range] / cabs(z + unit.ro[range]) * (1 << g), t0 = 2 * PI * u01();
    double hum = unit.hum * 880 * unit.rf[range] * (1 << g) * cabs(z) / (cabs(z) + 1e5);
    for (uint32_t k = 0; k < SIG_HALF; k++) {
        uint32_t n = (which * SIG_HALF + k) % ns; double a = 2 * PI * n / ns; bool old = k < 60;
        double complex r = old ? q : p; double l = (old ? lim0 : lim), gg = 1 << (old ? old_gain : g);
        double y = creal(r) * cos(a) - cimag(r) * sin(a) + jump * (old ? 1 << old_gain : 1 << g) * exp(-(double)k * dt / 0.007) * ((old ? old_ch : c) ? 1 : fmin(1, cabs(p) / amp / (1 << g)));
        if (y > l * gg) y = l * gg;
        if (y < -l * gg) y = -l * gg;
        if (!c) y += hum * sin(2 * PI * 100.05 * (now + k * dt));
        y += dc[old ? old_gain : g] + nz * gauss() + tone * sin(t0 + 2 * PI * 20750 * k * dt);
        x[k] = (uint16_t)(y < 5 ? 5 : y > 4085 ? 4085 : lrint(y));
    }
    now += SIG_HALF * dt;
    jump *= exp(-SIG_HALF * dt / 0.007); old_ch = c; old_gain = g; half_no++;
    sig_half(x, which, false);
}
