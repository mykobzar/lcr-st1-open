/* The measuring core on the simulated instrument: the integer sums, ranging, corrections and calibration as on the device. */
#include "frontend.h"
#include "calrun.h"
#include "derive.h"
#include <complex.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
static int checks, fails;
#define CHECK(x, ...) do { checks++; if (!(x)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
void hal_wdt_feed(void) {}
uint32_t hal_lock(void) { return 0; }
void hal_unlock(uint32_t m) { (void)m; }
static cal_t cal;
static void part(double r, double l, double c) { unit_part_r = r; unit_part_l = l; unit_part_c = c; }
static int halves;
static bool reading(meas_t *m, int max) { for (halves = 0; halves < max; halves++) { frontend_run(); meas_step(); if (meas_result(m)) return true; } return false; }
static double complex get(const meas_t *m) { return m->z.re + I * m->z.im; }

static double slip;                                         /* the contact moves during a step: 0..slip ohm */
static uint32_t cal_part(int step, double r) { part(r, 0, 0); calrun_start((uint32_t)step); uint32_t st; int n = 0; while ((st = calrun_step()) == CAL_BUSY && n++ < 20000) { if (slip > 0 && n % 200 == 0) unit_part_r = r + slip * (rand() % 1000) / 1000.0; frontend_run(); } halves = n; return st; }
static void calibrate(double r100, double r10k, bool transfer)
{
    int n = 0;
    cal_nominal(&cal); calrun_begin(); unit.hum = 1e-8;     /* as on the instrument at open jaws */
    CHECK(cal_part(CAL_OPEN, -1) == CAL_DONE, "open"); n += halves; CHECK(cal_part(CAL_SHORT, 0) == CAL_DONE, "short"); n += halves;
    CHECK(!calrun_solve(&cal, 100, 0) && !cal.level, "an incomplete run was accepted");
    CHECK(cal_part(CAL_R100, r100) == CAL_DONE, "r100"); n += halves; CHECK(cal_part(CAL_R10K, r10k) == CAL_DONE, "r10k"); n += halves;
    CHECK(calrun_percent() == 100 && calrun_solve(&cal, (float)r100, transfer ? 0 : (float)r10k), "solve");
    printf("calibration: %.0f s of measuring; ", n * 0.0045);
    meas_init(&cal); meas_force_range(-1); unit.hum = 0;
}

static double worst_z, worst_deg; static int worst_moves;
static void one(int f, int level, const char *name, double floor_)
{
    meas_t m = {0}; double hz = sig_freq[f].hz; double complex t = part_z(hz);
    meas_set(f, meas_amp[f][level], MEAS_NORMAL);
    bool ok = reading(&m, 400); int h = halves; CHECK(ok, "%s f%d: no reading", name, f); if (!ok) return;
    double complex q = get(&m) / t; double e = fabs(cabs(q) - 1), d = fabs(carg(q)) * 180 / M_PI, n = 4 * m.ez / cabs(t), lim = 0.001 + n + floor_ / cabs(t);
    if (cabs(t) > 0.9 && cabs(t) < 1.1e6) { if (e > worst_z) worst_z = e; if (d > worst_deg) worst_deg = d; }
    if (h > worst_moves) worst_moves = h;
    CHECK(e < lim && d < 0.05 + n * 57.3 + floor_ / cabs(t) * 57.3, "%s f%d level %d: |Z| %+.4f %%, %.3f deg, se %.4f %%, range %d gains %d %d q %d", name, f, level, 100 * (cabs(q) - 1), carg(q) * 57.3, 100 * m.se, m.range, m.gv, m.gi, m.quality);
    CHECK(!(m.quality & (Q_OVERLOAD | Q_LOST | Q_BASIC)), "%s f%d quality %d", name, f, m.quality);
}
static void matrix(void)
{
    static const double r[] = { 0.01, 0.1, 1, 10, 47, 100, 470, 1e3, 3.3e3, 5e3, 6.8e3, 7.5e3, 9e3, 1e4, 2.2e4, 4.7e4, 1e5, 1e6, 1e7 };
    static const double c[] = { 10e-12, 100e-12, 1e-9, 10e-9, 100e-9, 1e-6, 100e-6, 1e-3 }, l[] = { 5.9e-6, 100e-6, 1e-3, 0.1, 1 };
    char n[40];
    for (int lv = 0; lv < 2; lv++) for (int f = 0; f < 3; f++) {
        for (unsigned k = 0; k < sizeof r / sizeof *r; k++) { part(r[k], 0, 0); snprintf(n, sizeof n, "R %g", r[k]); one(f, lv, n, 2e-4); }
        for (unsigned k = 0; k < sizeof c / sizeof *c; k++) { part(0.02, 0, c[k]); snprintf(n, sizeof n, "C %g", c[k]); one(f, lv, n, 2e-4); }
        for (unsigned k = 0; k < sizeof l / sizeof *l; k++) { part(0.03 + 100 * l[k], l[k], 0); snprintf(n, sizeof n, "L %g", l[k]); one(f, lv, n, 2e-4); }
    }
}

int main(int argc, char **argv)
{
    int s = argc > 1 ? atoi(argv[1]) : 0;                   /* number of the simulated unit; 0 = the nominal one */
    for (int k = 0; k < 8; k++) unit.g[k] = (double[]){ 1, 2.005, 4.02, 8.05, 16.1, 32.2, 64.4, 129 }[k];
    if (s) frontend_random((unsigned)s);
    calibrate(s & 1 ? 99.3 : 100.4, s & 1 ? 10130 : 9950, s & 1);
    matrix();
    printf("unit %d, 1 ohm - 1 Mohm: worst |Z| %.3f %%, worst phase %.3f deg; longest wait for a reading %d halves\n", s, 100 * worst_z, worst_deg, worst_moves);
    /* a contact that moves in the 100 ohm step moves all frequencies alike */
    { cal_t was = cal, now; slip = 0.08; uint32_t st = cal_part(CAL_R100, 100); slip = 0; CHECK(cal_part(CAL_R10K, 10000) == CAL_DONE, "r10k again");
      if (st == CAL_DONE) { CHECK(calrun_solve(&now, 100, 0), "solve"); double q[3]; for (int f = 0; f < 3; f++) q[f] = now.f[f].k[0].re / was.f[f].k[0].re;
        CHECK(fabs(q[0] / q[1] - 1) < 2e-4 && fabs(q[2] / q[1] - 1) < 2e-4, "contact: %.5f %.5f %.5f", q[0], q[1], q[2]); printf("moving contact: K %.5f %.5f %.5f; ", q[0], q[1], q[2]); }
      else { CHECK(st == CAL_UNSTEADY, "state %u", (unsigned)st); printf("moving contact: refused; "); }
      meas_init(&cal); meas_force_range(-1); }
    /* several clampings of the 100 ohm part: the lowest wins in any order, a failed one changes nothing */
    { static const double add[] = { 0.2, 0.01, 0.1, 0.0 }; cal_t now; CHECK(cal_part(CAL_OPEN, -1) == CAL_DONE, "open");      /* not a new run: the clampings above count */
      calrun_begin(); CHECK(!calrun_clamped() && calrun_spread() < 0, "no clampings yet");
      unit.hum = 1e-8; CHECK(cal_part(CAL_OPEN, -1) == CAL_DONE && cal_part(CAL_SHORT, 0) == CAL_DONE && cal_part(CAL_R10K, 10000) == CAL_DONE, "steps");
      double lo = 1;
      for (int k = 0; k < 4; k++) {
        CHECK(cal_part(CAL_R100, 100 + add[k]) == CAL_DONE && calrun_clamps() == (uint32_t)k + 1, "clamping %d", k); if (add[k] < lo) lo = add[k];
        CHECK(cal_part(CAL_R100, 120) == CAL_BAD_PART && calrun_clamps() == (uint32_t)k + 1 && calrun_done() == 15, "a wrong part in between");
        CHECK(calrun_solve(&now, 100, 0), "solve"); double q = now.f[1].k[0].re / cal.f[1].k[0].re;
        CHECK(calrun_clamped() == (k == 3), "enough after %d, spread %g", k + 1, calrun_spread());
        meas_init(&now); part(1000, 0, 0); meas_set(F_1K, meas_amp[1][1], MEAS_NORMAL); meas_t m; reading(&m, 400); reading(&m, 400); CHECK(fabs(creal(get(&m)) / 1000 * (1 + lo / 100) - 1) < 5e-4, "clamping %d: 1 kohm reads %g, K %g", k, creal(get(&m)), q); }
      unit.hum = 0; meas_init(&cal); meas_force_range(-1); }
    /* a part put on after open jaws and after a short gives the same */
    meas_t a, b; part(-1, 0, 0); meas_set(F_1K, meas_amp[1][1], MEAS_NORMAL); CHECK(reading(&a, 400) && a.quality & Q_OPEN && a.range == 1, "open jaws: q %d", a.quality);
    part(1, 0, 0); reading(&a, 400); reading(&a, 400); part(0, 0, 0); reading(&b, 400); CHECK(b.range == 0 && !(b.quality & Q_OPEN), "short"); part(1, 0, 0); reading(&b, 400); reading(&b, 400);
    CHECK(cabs(get(&a) / get(&b) - 1) < 0.001, "from open %g, from short %g", creal(get(&a)), creal(get(&b)));
    /* wrong parts are refused, the calibration in use stays */
    CHECK(cal_part(CAL_OPEN, 1e6) == CAL_BAD_PART && cal_part(CAL_SHORT, 5) == CAL_BAD_PART && cal_part(CAL_R100, 120) == CAL_BAD_PART && cal_part(CAL_R10K, 1000) == CAL_BAD_PART && cal_part(CAL_R100, -1) == CAL_BAD_PART, "a wrong part was accepted");
    meas_init(&cal);
    cal_freq_t c = cal.f[1]; cal_raw_t w = { cf_(700, -100), cf_(0.0003f, 0), cf_(1.2f, 0), cf_(100, 0), cf_(1, 0) }; CHECK(!cal_solve(&c, &w, 100, 10000, 0), "wrong 100 ohm accepted");
    bool ok = true; cf g[8]; part(1000, 0, 0); meas_gains_start(1, CH_I); while (!meas_gains_step(g, &ok)) frontend_run(); CHECK(!ok, "gain run with a part in the jaws accepted");
    derived_t d; derive(&d, cf_(0.5f, -1591.549f), 1000); CHECK(fabsf(d.cs * 1e9f - 100) < 0.001f && fabsf(d.d - 0.000314f) < 1e-6f, "derive C");
    derive(&d, cf_(0, 0), 1000); derive(&d, cf_(1, 0), 1000); CHECK(d.rp == 1 && isinf(d.lp), "derive R");
    /* the stated error is the real scatter, at 10 mohm as well as at 1 Mohm */
    for (int k = 0; k < 3; k++) {
        double r = (double[]){ 0.01, 100, 1e6 }[k], q = 0, e = 0; double complex sum = 0; const int n = 30;
        part(r, 0, 0); meas_set(F_1K, meas_amp[1][1], MEAS_NORMAL); reading(&a, 400);
        for (int i = 0; i < n; i++) { CHECK(reading(&a, 400), "no reading"); double complex z = get(&a) - r; sum += z; q += creal(z * conj(z)); e += a.ez; }
        q = sqrt(q / n - creal(sum * conj(sum)) / n / n); e /= n;
        CHECK(q / e > 0.4 && q / e < 1.3, "R %g: scatter %g, stated %g ohm", r, q, e);
    }
    /* the mains at 100 Hz: 10 nS next to 1 uS is 1 % without the change of sign */
    unit.hum = 1e-8; double hw = 0, hs = 0; part(1e6, 0, 0); meas_set(F_100, meas_amp[0][1], 8); reading(&a, 900);
    for (int i = 0; i < 20; i++) { CHECK(reading(&a, 900), "no reading"); hw = fmax(hw, cabs(get(&a) / 1e6 - 1)); hs += a.ez / 1e6 / 20; }
    CHECK(hw < 0.0007 + 4 * hs && hs < 0.0006, "mains: 1 Mohm at 100 Hz off by %.3f %%", 100 * hw); printf("mains 10 nS: 1 Mohm at 100 Hz within %.3f %%, stated error %.3f %%; ", 100 * hw, 100 * hs); unit.hum = 0;
    /* a bounce of the contact in one group is dropped */
    part(100, 0, 0); meas_set(F_1K, meas_amp[1][1], 12); for (int k = 0; k < 60; k++) { unit_part_r = k == 40 ? 160 : 100; frontend_run(); meas_step(); }
    while (!meas_result(&a)) { frontend_run(); meas_step(); }
    CHECK(a.quality & Q_DROPPED && fabs(cabs(get(&a)) - 100) < 0.05, "bounce: %g ohm, kept %d", cabs(get(&a)), a.kept);
    printf("meas: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
