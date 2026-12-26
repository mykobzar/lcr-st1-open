/* Diode and continuity: a simulated exponential diode behind a model of the circuit (source resistance, AC coupling, ADC noise). */
#include "probe.h"
#include "hal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static int checks, fails;
#define CHECK(x, ...) do { checks++; if (!(x)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
void hal_wdt_feed(void) {}
uint32_t hal_lock(void) { return 0; }
void hal_unlock(uint32_t m) { (void)m; }
static uint32_t ch, half_no, adc_t, dac_t, dac_n; static const uint16_t *dac;
void hal_sig_start(uint32_t a, uint32_t d, const uint16_t *t, uint32_t n) { adc_t = a; dac_t = d; dac = t; dac_n = n; half_no = 0; }
void hal_sig_pga(uint32_t c, uint32_t g) { ch = c; (void)g; }
void hal_sig_adc(uint32_t s, uint32_t d) { (void)s; (void)d; }
void hal_sig_range(uint32_t r) { (void)r; }
uint32_t hal_sig_pos(void) { return half_no & 1 ? 1930 : 10; }
static struct { double is, n, rs, par, r; int pol; double tau; } P;       /* diode with series and parallel resistance, or a resistor r */
static double hv, hi_, lv, li;
static double amps(double v) { return P.r > 0 ? v / P.r : (P.is > 0 ? P.is * (exp(fmin(v / (P.n * 0.0257), 60)) - 1) : 0) + v / P.par; }
static void solve(double s, double *v, double *i)
{
    if (P.r <= 0) s *= P.pol;
    double a = -1.2, b = 1.2;                                             /* junction voltage */
    for (int k = 0; k < 40; k++) { double m = (a + b) / 2, c = amps(m); if (m + c * (100.5 + (P.r > 0 ? 0 : P.rs)) > s) b = m; else a = m; }
    double c = amps(a); *i = c * (P.r > 0 ? 1 : P.pol); *v = (a + (P.r > 0 ? 0 : c * P.rs)) * (P.r > 0 ? 1 : P.pol);
}
static double noise(void) { double s = 0; for (int k = 0; k < 12; k++) s += rand() / (double)RAND_MAX; return s - 6; }
static void half(void)
{
    static uint16_t x[SIG_HALF]; double dt = adc_t / 48e6, a = exp(-dt / P.tau);
    for (uint32_t k = 0; k < SIG_HALF; k++) {
        uint64_t t = (uint64_t)(half_no * (uint64_t)SIG_HALF + k) * adc_t; double s = (dac[t / dac_t % dac_n] - 2048) * 0.95 * 3.3 / 4096, v, i;
        solve(s, &v, &i); v *= 4096 / 3.3; i *= 100 * 4096 / 3.3;
        hv = a * (hv + v - lv); lv = v; hi_ = a * (hi_ + i - li); li = i;
        double y = 2045 + (ch ? hv : hi_) + 2.1 * noise(); x[k] = (uint16_t)(y < 0 ? 0 : y > 4095 ? 4095 : lrint(y));
    }
    sig_half(x, half_no++ & 1, false);
}
static diode_t get(void) { diode_t d = {0}; diode_start(); for (int n = 0, got = 0; n < 200 && got < 2; n++) { half(); got += diode_step(&d); } return d; }
static double truth(double ma) { return 1000 * (P.n * 0.0257 * log(ma / 1000 / P.is + 1) + ma / 1000 * P.rs); }
int main(void)
{
    static const struct { const char *name; double is, n, rs; } parts[] = { { "Schottky", 4e-7, 1.02, 0.3 }, { "small Schottky", 5e-8, 1.05, 5 }, { "1N4148", 4e-9, 1.9, 0.6 } };
    for (unsigned k = 0; k < 3; k++) for (int pol = -1; pol < 2; pol += 2) for (int t = 0; t < 3; t++) {
        P.is = parts[k].is; P.n = parts[k].n; P.rs = parts[k].rs; P.par = 1e9; P.r = 0; P.pol = pol; P.tau = 0.0070 + 0.001 * t;
        diode_t d = get(); CHECK(d.kind == DIODE_OK && d.pol == pol, "%s: kind %d pol %d", parts[k].name, d.kind, d.pol);
        for (int q = 0; q < DIODE_MA; q++) { double w = truth(diode_ma[q]); if (d.pk_ma > diode_ma[q] * 1.1) CHECK(fabs(d.mv[q] - w) < 6, "%s tau %.4f %g mA: %.1f mV, true %.1f", parts[k].name, P.tau, diode_ma[q], d.mv[q], w); }
        CHECK(fabs(d.pk_mv - truth(d.pk_ma)) < 8, "%s peak %.2f mA %.1f mV, true %.1f", parts[k].name, d.pk_ma, d.pk_mv, truth(d.pk_ma));
        if (t == 1 && pol > 0) printf("%-14s 0.3/1/3 mA: %.0f %.0f %.0f mV (true %.0f %.0f %.0f), peak %.2f mA %.0f mV, time constant %.2f ms\n", parts[k].name, d.mv[0], d.mv[1], d.mv[2], truth(.3), truth(1), truth(3), d.pk_ma, d.pk_mv, 1000 / d.rate);
    }
    diode_t d; P.tau = 0.0083; P.is = 1e-20; P.n = 1.8; P.pol = 1; d = get(); CHECK(d.kind == DIODE_NONE, "LED: %d", d.kind);
    P.is = 0; P.par = 1e12; d = get(); CHECK(d.kind == DIODE_NONE, "open: %d", d.kind);
    for (int k = 0; k < 4; k++) { P.r = (double[]){ 0.01, 10, 100, 1000 }[k]; d = get(); CHECK(d.kind == DIODE_BOTH, "resistor %g: %d", P.r, d.kind); }
    bool on; float ohm; int n;
    P.r = 1e9; cont_start(30); for (n = 0; n < 20; n++) { half(); cont_step(&on, &ohm); } CHECK(!on, "open beeps");
    for (int k = 0; k < 5; k++) {
        double r = (double[]){ 0.1, 10, 28, 33, 100 }[k]; P.r = 1e9; for (n = 0; n < 30; n++) { half(); cont_step(&on, &ohm); }
        P.r = r; for (n = 0; n < 30; n++) { half(); cont_step(&on, &ohm); if (on) break; }
        CHECK(on == (r < 30), "%g ohm: %d (%.1f)", r, on, ohm); if (r < 30) CHECK(n < 4, "%g ohm: %d blocks", r, n);
        if (r < 30) { for (n = 0; n < 9; n++) { half(); cont_step(&on, &ohm); } CHECK(fabs(ohm - r) < 3, "%g ohm shown as %.1f", r, ohm); P.r = 33; for (n = 0; n < 20; n++) { half(); cont_step(&on, &ohm); CHECK(on, "hysteresis"); } }
    }
    printf("probe: %d checks, %d failed\n", checks, fails); return fails != 0;
}
