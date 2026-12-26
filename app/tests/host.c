/* Portable code of the firmware on the PC with a small simulated instrument: keys, commands, block sums, captures, screens. */
#define _GNU_SOURCE
#include "app.h"
#include "cmd.h"
#include "keys.h"
#include "work.h"
#include "inst.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); exit(1); } checks++; } while (0)
static int checks;

/* ---- the simulated instrument ---- */
static uint32_t now, raw_keys, backlight, off, feeds, rotations, beeps;
static keys_t keys;
static uint16_t lcd[135][240];
static char out[400000], in[200];
static uint32_t out_n;
static bool usb_open = true;
static uint32_t pga_ch, pga_gain, range_, adc_t, dac_t, dac_n, half_no, starts;
static uint16_t dac[SIG_DAC_MAX];

uint32_t hal_ms(void) { return now; }
void hal_wdt_feed(void) { feeds++; }
void hal_off(void) { off++; }
void hal_beep(uint32_t t) { beeps += t; }
uint32_t hal_keys_raw(void) { return raw_keys; }
uint32_t hal_key_event(void) { return keys_event(&keys); }
void hal_backlight(uint32_t p) { backlight = p; }
uint32_t hal_battery_mv(void) { return 3987; }
uint32_t hal_reset_cause(void) { return 8; }
void hal_lcd_rotate(bool r) { (void)r; rotations++; }
void hal_lcd_write(int x, int y, int w, int h, const uint16_t *px)
{
    CHECK(x >= 0 && y >= 0 && w > 0 && h > 0 && x + w <= 240 && y + h <= 135);
    for (int r = 0; r < h; r++) memcpy(&lcd[y + r][x], px + r * w, (size_t)w * 2);
}
void hal_sig_start(uint32_t a, uint32_t d, const uint16_t *t, uint32_t n) { adc_t = a; dac_t = d; dac_n = n; memcpy(dac, t, n * 2); half_no = 0; starts++; }
static uint32_t pages[2][512];
const uint32_t *hal_store_page(uint32_t c) { return pages[c]; }
bool hal_store_write(uint32_t c, const uint32_t *w) { memcpy(pages[c], w, 2048); return true; }
void hal_sig_adc(uint32_t s, uint32_t d) { (void)s; (void)d; }
void hal_sig_pga(uint32_t ch, uint32_t g) { pga_ch = ch; pga_gain = g; }
void hal_sig_range(uint32_t r) { range_ = r; }
uint32_t hal_sig_pos(void) { return half_no & 1 ? 1930 : 10; }
uint32_t hal_lock(void) { return 0; }
void hal_unlock(uint32_t m) { (void)m; }
bool hal_usb_mounted(void) { return usb_open; }
bool hal_usb_open(void) { return usb_open; }
uint32_t hal_usb_room(void) { return usb_open ? 4096 : 0; }
void hal_usb_trim(bool on) { (void)on; }
uint32_t hal_usb_trim_state(void) { return 0x2080; }
uint32_t hal_usb_frame(void) { return 0; }
bool hal_usb_edge(uint32_t *t, uint32_t *f) { (void)t; (void)f; return false; }
uint32_t hal_clock_ticks(uint32_t f) { return f * 48000; }
bool hal_usb_write(const char *s, uint32_t n) { CHECK(out_n + n < sizeof out); memcpy(out + out_n, s, n); out_n += n; out[out_n] = 0; return usb_open; }
int hal_usb_line(char *b, int cap) { int n = (int)strlen(in); if (!n) return -1; CHECK(n < cap); strcpy(b, in); in[0] = 0; return n; }

/* one half of the buffer: what the DAC table plays, through a gain; the first 16 samples after a switch still see the old path */
static uint16_t half[SIG_HALF];
static void run_half(bool lost)
{
    static uint32_t old = 99;
    uint32_t which = half_no & 1, path = pga_ch * 8 + pga_gain;
    for (uint32_t i = 0; i < SIG_HALF; i++) {
        uint64_t t = (uint64_t)(half_no * SIG_HALF + i) * adc_t;
        double d = dac[t / dac_t % dac_n] - 2048.0, g = pga_ch ? 1.0 : 0.25;
        uint32_t p = i < 16 ? old : path;
        double x = 2000 + d * g * 0.8 * pow(2, p & 7) + rand() % 5 - 2;
        half[i] = (uint16_t)(x < 0 ? 0 : x > 4095 ? 4095 : x);
    }
    old = path;
    half_no++;
    sig_half(half, which, lost);
}

static const char *ask(const char *line) { out_n = 0; out[0] = 0; strcpy(in, line); app_step(); return out; }
static void hold(uint32_t k, int ms) { raw_keys = k; for (; ms > 0; ms--) { now++; CHECK(!keys_tick(&keys, raw_keys)); } }

static bool freq_ok(void) { return sig_set.freq == F_1K; }

static void test_keys(void)
{
    keys_init(&keys, KEY_POWER);
    hold(KEY_POWER, 1200); hold(0, 50);
    CHECK(!keys_event(&keys));                      /* the press that switched the instrument on does nothing */
    hold(KEY_M, 5); hold(0, 50); CHECK(!keys_event(&keys));             /* bounce */
    hold(KEY_M, 60); CHECK(!keys_event(&keys)); hold(0, 50); CHECK(keys_event(&keys) == KEY_M);
    hold(KEY_PRESS, 900); CHECK(keys_event(&keys) == (KEY_PRESS | KEY_LONG)); hold(0, 50); CHECK(!keys_event(&keys));
    int n = 0;
    while (!keys_tick(&keys, KEY_POWER)) n++;
    CHECK(n == KEY_FORCE_MS - 1);
    keys_init(&keys, 0); raw_keys = 0;
}

static void test_commands(void)
{
    static const char *const bad[] = { "x", "AT", "ATE1", "set", "set 3 100 0", "set 0 2048 0", "set 0 100 2", "set 0 100 1 1", "set -1 0 0", "set 0 99999999999 0",
        "path V8", "path X0", "path V", "path V00", "blk 3 1 V0", "blk 0 1 V0", "blk 66 1 V0", "blk 2 17 V0", "blk 2 1", "blk 2 1 V0 Q", "blk 2 1 V0 V0 V0 V0 V0 V0 V0 V0 V0 V0 V0 V0 V0 V0 V0 V0 V0",
        "raw 0", "raw 17", "raw 4 V0", "raw 4 V0 4", "raw 4 V0 0", "bl 101", "lcd 3", "scr 6", "shot 1", "clk 0", "clk 1501", "trim 2" };
    for (uint32_t i = 0; i < sizeof bad / sizeof *bad; i++) { const char *a = ask(bad[i]); if (strcmp(a, "ERR\r\n")) printf("accepted: %s -> %s", bad[i], a); CHECK(!strcmp(a, "ERR\r\n")); }
    CHECK(*ask("   ") == 0);
    CHECK(strstr(ask("id"), "OK LCR-ST1 open firmware"));
    CHECK(strstr(ask("st"), "bat=3987") && strstr(out, "reset=8"));
    CHECK(strstr(ask("bl 40"), "OK") && backlight == 40);
    CHECK(strstr(ask("clk 1000"), "ticks=48000000"));
    for (uint32_t s = 0; s < 100000; s++) {         /* noise on the line must not break anything */
        char l[60]; int n = rand() % 59;
        for (int i = 0; i < n; i++) l[i] = "abklmprstwV0123I I 9 set raw blk path"[rand() % 37];
        l[n] = 0;
        out_n = 0; cmd_line(l);
    }
    ask("stop");
}

static void expect_sums(const uint16_t *x, uint32_t n, uint32_t start, uint32_t ns, double *re, double *im)
{
    *re = *im = 0;
    for (uint32_t i = 0; i < n; i++) { double p = 2 * M_PI * ((start + i) % ns) / ns; *re += x[i] * cos(p); *im -= x[i] * sin(p); }
}

static void test_signal(void)
{
    char l[60];
    for (int f = 0; f < 3; f++) {
        snprintf(l, sizeof l, "set %d 1000 0", f);
        uint32_t s0 = starts;
        CHECK(strstr(ask(l), "OK") && starts == s0 + 1 && range_ == 0);
        const sig_freq_t *q = &sig_freq[f];
        CHECK((uint32_t)q->dac_n * q->dac_ticks * q->hz == 48000000u && (uint32_t)q->ns * q->adc_ticks * q->hz == 48000000u);
        CHECK(SIG_BUF % q->ns == 0 && q->dac_n % q->ns != 0);
        uint16_t lo = 4095, hi = 0;
        for (uint32_t i = 0; i < dac_n; i++) { if (dac[i] < lo) lo = dac[i]; if (dac[i] > hi) hi = dac[i]; }
        CHECK(lo == 1048 && hi == 3048 && dac[0] == 2048);
        /* raw capture: the phasor of the samples against the known signal */
        ask("path V1"); run_half(false); ask("raw 4"); out_n = 0;
        for (int i = 0; i < 5; i++) run_half(false);
        app_step();
        CHECK(strstr(out, "R n=7680") && strstr(out, "E sum="));
        double re, im;
        expect_sums(sig_cap, 7680, sig_capinfo.first * SIG_HALF, q->ns, &re, &im);
        double a = hypot(re, im) * 2 / 7680, ph = atan2(im, re) * 180 / M_PI;
        double hold_deg = 180.0 / q->dac_n;         /* a held DAC step delays by half a step; the samples sit on its left edge */
        CHECK(fabs(a - 1600) < 3 && fabs(ph + 90 + hold_deg) < 180.0 / q->ns + 0.1);
        /* blocks: same signal, and exact integer sums from the captured samples */
        ask("blk 2 1 V1 I3 V1"); 
        for (int i = 0; i < 40; i++) run_half(false);
        out_n = 0; app_step();
        int lines = 0; long seq, first, n, min, max; long long r, m, sx; unsigned long long xx; char p[4];
        for (char *c = strtok(out, "\r\n"); c; c = strtok(0, "\r\n"), lines++) {
            CHECK(sscanf(c, "B %ld %3s %ld %ld %lld %lld %lld %llu %ld %ld", &seq, p, &first, &n, &r, &m, &sx, &xx, &min, &max) == 10);
            CHECK(seq == lines && n == 2 && !strcmp(p, seq % 3 == 1 ? "I3" : "V1"));
            CHECK(fabs(hypot((double)r, (double)m) / SIG_SCALE * 2 / SIG_BUF - 1600) < 3 && min > 300 && max < 3700 && sx > 0 && xx > 0);
        }
        CHECK(lines >= 14 && sig_lost() == 0 && sig_dropped() == 0);
    }
    /* sums are exact: one block over a known buffer */
    ask("blk 2 0 V0"); run_half(false);
    int64_t re = 0, im = 0; uint64_t xx = 0; uint32_t sx = 0, ns = sig_freq[2].ns;
    for (int h = 0; h < 2; h++) {
        run_half(false);
        for (uint32_t i = 0; i < SIG_HALF; i++) {
            float a = 6.28318531f / (float)ns;
            re += (int64_t)half[i] * lrintf(SIG_SCALE * sinf(6.28318531f * (float)(i % ns + ns / 4) / (float)ns));
            im -= (int64_t)half[i] * lrintf(SIG_SCALE * sinf(6.28318531f * (float)(i % ns) / (float)ns)); (void)a;
            sx += half[i]; xx += (uint32_t)half[i] * half[i];
        }
    }
    sig_block_t b;
    CHECK(sig_block(&b) && b.re == re && b.im == im && b.sx == sx && b.sxx == xx && !sig_block(&b));
    /* a missed half restarts the block and is counted */
    ask("blk 4 1 V0"); run_half(false); run_half(false); run_half(false); run_half(true);
    for (int i = 0; i < 3; i++) run_half(false);
    CHECK(!sig_block(&b)); run_half(false); run_half(false); CHECK(sig_block(&b) && b.halves == 4 && sig_lost() == 1);
    /* the queue overflows without damage when nobody reads */
    ask("blk 2 0 V0"); for (int i = 0; i < 600; i++) run_half(false);
    CHECK(sig_dropped() > 100); int n = 0; while (sig_block(&b)) n++; CHECK(n == 127);
    /* capture with a switch in the middle */
    ask("path V0"); run_half(false); ask("raw 4 I2 2"); for (int i = 0; i < 6; i++) run_half(false);
    CHECK(sig_captured() && pga_ch == 0 && pga_gain == 2 && sig_capinfo.lost == 0);
    out_n = 0; app_step(); CHECK(strstr(out, "sw_from="));
    /* the PC goes away: nothing piles up */
    ask("blk 2 0 V0"); usb_open = false; for (int i = 0; i < 300; i++) { run_half(false); app_step(); } CHECK(sig_dropped() == 0); usb_open = true;
    ask("stop");
}

int main(int argc, char **argv)
{
    CHECK(argc > 1 && argv[1]);
    test_keys();
    app_init();
    CHECK(backlight == set_now.bright && ui_page() == PG_MAIN && freq_ok());
    test_commands();
    test_signal();
    printf("host: %d checks passed\n", checks);
    return 0;
}
