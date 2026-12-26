/* The working screens used like a person does: parts in the jaws of the simulated front end, keys, menu, a whole calibration.
 * Every changed picture is compared with a full redraw.  work_test <directory for the pictures> */
#include "frontend.h"
#include "work.h"
#include "show.h"
#include "cmd.h"
#include "keys.h"
#include "inst.h"
#include "store.h"
#include "calrun.h"
#include "fn_fonts.h"
#include "eseries.h"
#include "derive.h"
#include "clock.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int checks, fails;
#define CHECK(x, ...) do { checks++; if (!(x)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
static double t_ms; static keys_t keys; static uint32_t raw, light, beeps, offs, rot, bat = 3987, writes; static bool usb; static char in[100], out[4000];
static uint16_t lcd[135][240], keep[135][240]; static uint32_t page_[2][512]; static const char *dir;
uint32_t hal_ms(void) { return (uint32_t)t_ms; }
void hal_wdt_feed(void) {}
void hal_off(void) { offs++; }
uint32_t hal_keys_raw(void) { return raw; }
uint32_t hal_key_event(void) { return keys_event(&keys); }
void hal_backlight(uint32_t p) { light = p; }
void hal_beep(uint32_t ms) { if (ms) beeps++; }
uint32_t hal_battery_mv(void) { return bat; }
uint32_t hal_reset_cause(void) { return 0; }
void hal_lcd_rotate(bool r) { rot = r; }
void hal_lcd_write(int x, int y, int w, int h, const uint16_t *px) { for (int r = 0; r < h; r++) memcpy(&lcd[y + r][x], px + r * w, (size_t)w * 2); }
uint32_t hal_lock(void) { return 0; }
void hal_unlock(uint32_t m) { (void)m; }
const uint32_t *hal_store_page(uint32_t c) { return page_[c]; }
bool hal_store_write(uint32_t c, const uint32_t *w) { writes++; memcpy(page_[c], w, 2048); return true; }
bool hal_usb_mounted(void) { return usb; }
bool hal_usb_open(void) { return usb; }
uint32_t hal_usb_room(void) { return usb ? 4096 : 0; }
/* the PC's frames against the clock of the instrument, which is `off_free` too fast by itself and `off_trim` when trimmed */
static double off_free, off_trim, pc_ms; static bool trimmed = true;
void hal_usb_trim(bool on) { trimmed = on; }
static double off_now(void) { return trimmed && usb ? off_trim : off_free; }
uint32_t hal_usb_frame(void) { return (uint32_t)pc_ms & 0x7FF; }
bool hal_usb_edge(uint32_t *t, uint32_t *f) { if (!usb) return false; double n = floor(pc_ms) + 1; *f = (uint32_t)n & 0x7FF; *t = (uint32_t)(uint64_t)((t_ms + (n - pc_ms) * (1 + off_now())) * 48000); return true; }
uint32_t hal_usb_trim_state(void) { return 0; }
uint32_t hal_clock_ticks(uint32_t f) { return f; }
bool hal_usb_write(const char *s, uint32_t n) { snprintf(out, sizeof out, "%.*s", (int)n, s); return true; }
int hal_usb_line(char *b, int cap) { (void)cap; int n = (int)strlen(in); if (!n) return -1; strcpy(b, in); in[0] = 0; return n; }

static void ppm(const char *name)
{
    char p[300]; snprintf(p, sizeof p, "%s/work_%s.ppm", dir, name); FILE *f = fopen(p, "wb"); if (!f) exit(2);
    fprintf(f, "P6\n240 135\n255\n");
    for (int i = 0; i < 240 * 135; i++) { uint16_t v = lcd[i / 240][i % 240]; fputc((v >> 11) * 255 / 31, f); fputc((v >> 5 & 63) * 255 / 63, f); fputc((v & 31) * 255 / 31, f); }
    fclose(f);
}
void app_step(void);
static void run(double ms)                                  /* time passes: 1 ms ticks, halves of the buffer, the main loop */
{
    static double next;
    for (double end = t_ms + ms; t_ms < end; ) {
        t_ms++; if (usb) pc_ms += 1 / (1 + off_now()); keys_tick(&keys, raw);
        if (t_ms >= next) { frontend_run(); next = t_ms + SIG_HALF * sig_freq[sig_set.freq].adc_ticks / 48e3; }
        app_step();
    }
}
static void same(const char *what) { memcpy(keep, lcd, sizeof lcd); ui_draw_now(); int n = 0; for (int i = 0; i < 135 * 240; i++) n += keep[i / 240][i % 240] != lcd[i / 240][i % 240]; CHECK(!n, "%s: %d pixels differ from the full redraw", what, n); }
static void texts(void);
extern int lcr_overlaps; static uint16_t copy[135][240];
static void to_copy(void *u, int x, int y, int w, int h, const uint16_t *px) { (void)u; for (int r = 0; r < h; r++) memcpy(&copy[y + r][x], px + r * w, (size_t)w * 2); }
static void shot(const char *name) { lcr_overlaps = 0; same(name); ppm(name); texts(); CHECK(!lcr_overlaps, "%s: a value covers its label", name); ui_shot(to_copy); CHECK(!memcmp(copy, lcd, sizeof lcd), "%s: the screenshot differs", name); }
/* a line must fit its tile, a paragraph its two lines */
static void fits(const char *t, const fn_font_t *f, int w) { CHECK(!t || fn_text_width(f, t) <= w, "text too long by %d: %s", fn_text_width(f, t) - w, t); }
static void para(const char *t) { char l[80]; int n = 1; l[0] = 0; for (const char *p = t; *p; ) { char w[80], c[170]; int k = 0; while (*p && *p != ' ') w[k++] = *p++; w[k] = 0; while (*p == ' ') p++;
    snprintf(c, sizeof c, "%s%s%s", l, *l ? " " : "", w); if (fn_text_width(&fn_font_text17, c) > 200) { n++; snprintf(l, sizeof l, "%s", w); } else snprintf(l, sizeof l, "%.79s", c); } CHECK(n <= 2, "%d lines: %s", n, t); }
static void texts(void)
{
    const lcr_task *t = ui_task(); const lcr_ask *a = ui_ask();
    if (ui_page() == PG_CAL) { fits(t->line1, &fn_font_text20, 216); fits(t->line2, &fn_font_text17, 218); fits(t->title, &fn_font_text17, 150); }
    if (ui_page() == PG_ASK_CAL || ui_page() == PG_ASK_SAVE) { fits(a->ask, &fn_font_text20, 216); para(a->more); fits(a->btn[0], &fn_font_text17, 98); fits(a->btn[1], &fn_font_text17, 98); }
}
/* the test names what the wheel does, not the pin: IN = next.  With the picture turned the pins stay, as the hand does */
static void press(uint32_t k) { if (!set_now.wheel && (k == KEY_IN || k == KEY_OUT)) k ^= KEY_IN | KEY_OUT; raw = k; run(40); raw = 0; run(40); }
static void longp(uint32_t k) { raw = k; run(850); raw = 0; run(40); }
static void part(double r, double l, double c) { unit_part_r = r; unit_part_l = l; unit_part_c = c; }
static void open_(void) { part(-1, 0, 0); }
static uint32_t freq(void) { return sig_set.freq; }
void app_init(void);
/* what the main screen shows, read back through show.c on the same part */
static double shown; static lcr_view got;
static void look(int mode, int model) { show_t s; show_reset(&s); memset(&got, 0, sizeof got); meas_t m; meas_init(&cal_now); meas_set(freq(), meas_amp[freq()][set_now.level], 6); int n = 0; while (n < 3) { frontend_run(); meas_step(); if (meas_result(&m)) { n++; t_ms += 400; show_meas(&s, &got, &m, (uint32_t)mode, (uint32_t)model, hal_ms()); } }
    shown = got.kind == V_FIX ? got.mant * pow(10, -got.e10) : got.mant * pow(10, got.e10); }

static void quick_step(uint32_t s, double r) { part(r, 0, 0); calrun_start(s); uint32_t q; while ((q = calrun_step()) == CAL_BUSY) frontend_run(); CHECK(q == CAL_DONE, "step %u", (unsigned)s); }
static void quick(void)                                     /* the same calibration without the screens */
{
    unit.hum = 1e-8; calrun_begin(); quick_step(CAL_OPEN, -1); quick_step(CAL_SHORT, 0); quick_step(CAL_R100, 100); quick_step(CAL_R10K, 10000); unit.hum = 0; open_();
    CHECK(calrun_solve(&cal_now, 100, 0) && store_save(&cal_now, &set_now) == STORE_OK, "calibration"); ui_init();
}

static void calibration(double contact)
{
    longp(KEY_M); CHECK(ui_page() == PG_MENU, "menu"); for (int i = 0; i < 13; i++) press(KEY_IN);
    press(KEY_PRESS); CHECK(ui_page() == PG_ASK_CAL, "question"); shot("cal_ask"); press(KEY_PRESS); CHECK(ui_page() == PG_CAL, "started"); open_();
    unit.hum = 1e-8; run(500); shot("cal_open"); double t0 = t_ms; int seen = 0;
    while (ui_page() == PG_CAL && t_ms - t0 < 240000) {        /* the user follows the beeps: a part when it is asked for */
        uint32_t b = beeps, d = calrun_done(), k = calrun_clamps();
        run(200); texts();
        if (calrun_done() == d && calrun_clamps() == k) { if (seen == 0 && calrun_percent() > 25 && calrun_percent() < 59) { shot("cal_run"); seen = 1; } continue; }
        CHECK(beeps > b, "a finished step must beep"); open_(); run(1500); d = calrun_done();
        if (d == 1) { part(0, 0, 0); }
        else if (d == 3 || (d == 7 && !calrun_clamped())) { if (calrun_clamps() == 1) shot("cal_again"); part(100 + contact * (calrun_clamps() == 1 ? 0 : 1 + calrun_clamps() % 3), 0, 0); }
        else if (d == 7) { part(470, 0, 0); run(1500); shot("cal_wrong"); CHECK(ui_page() == PG_CAL && calrun_done() == 7, "a wrong part must wait"); part(10000, 0, 0); }
    }
    printf("calibration by keys: %.0f s, %u clampings; ", (t_ms - t0) / 1000, (unsigned)calrun_clamps());
    CHECK(ui_page() == PG_ASK_SAVE, "end of the calibration: page %u", (unsigned)ui_page()); shot("cal_save");
    unit.hum = 0; open_();
}

int main(int argc, char **argv)
{
    int what = argc > 2 ? atoi(argv[2]) : 0;                /* 0 calibration, 1 parts and modes, 2 menu, PC, power, 3 compare and zero, 4 clock */
    dir = argc > 1 ? argv[1] : "."; memset(page_, 0xFF, sizeof page_); frontend_random(3); keys_init(&keys, KEY_POWER); raw = KEY_POWER; open_();
    app_init(); run(1500); CHECK(!offs && light == 100 && ui_page() == PG_MAIN, "start"); raw = 0; run(1000); CHECK(!offs, "the start key switched it off"); shot("open");
    CHECK(!writes, "flash written at the start");
    CHECK(freq() == F_1K, "rest frequency");

    if (what) quick();
    if (what == 0) {
    calibration(0.05); press(KEY_PRESS); CHECK(ui_page() == PG_MAIN && cal_now.level == 1 && writes == 1 && store_seq() == 1, "saved: writes %u", (unsigned)writes); run(300); shot("cal_done");
    }
    if (what == 1) {

    /* parts: value, automatic frequency */
    static const struct { double r, l, c, v; int f, unit; const char *name; } p[] = {
        { 100, 0, 0, 100, F_1K, 'R', "r100" }, { 10000, 0, 0, 1e4, F_1K, 'R', "r10k" }, { 1e6, 0, 0, 1e6, F_1K, 'R', "r1m" }, { 0.1, 0, 0, 0.1, F_1K, 'R', "r01" }, { 0.02, 0, 100e-12, 100e-12, F_10K, 'F', "c100p" }, { 0.5, 0, 98.74e-9, 98.74e-9, F_1K, 'F', "c99n" },
        { 0.05, 0, 470e-6, 470e-6, F_100, 'F', "c470u" }, { 0.03, 5.9e-6, 0, 5.9e-6, F_10K, 'H', "l5u9" }, { 1, 10e-3, 0, 10e-3, F_1K, 'H', "l10m" }, { 200, 5, 0, 5.0202, F_100, 'H', "l5" } };
    for (unsigned i = 0; i < sizeof p / sizeof *p; i++) {
        open_(); run(1500); part(p[i].r, p[i].l, p[i].c); uint32_t b = beeps; run(5000);
        CHECK((int)freq() == p[i].f, "%s: frequency %u", p[i].name, (unsigned)freq()); CHECK(beeps == b + 1, "%s: %u clicks", p[i].name, (unsigned)(beeps - b)); shot(p[i].name);
        look(M_AUTO, 0); char u = p[i].unit == 'R' ? (got.kind == V_FIX ? 'm' : '\xCE') : p[i].unit; if (p[i].unit == 'R' && got.kind == V_FIX) shown /= 1000;
        CHECK(fabs(shown / p[i].v - 1) < 0.003, "%s shows %g", p[i].name, shown); CHECK(got.base[0] == u, "%s: unit %s", p[i].name, got.base); ui_draw_now(); press(KEY_IN); press(KEY_OUT);
    }
    /* another part without open jaws in between */
    open_(); run(1000); part(100, 0, 0); run(2000); part(0.02, 0, 100e-12); run(3000); CHECK(freq() == F_10K, "changed part: %u", (unsigned)freq());
    /* the widest helpers: a negative phase of two digits, small and large ESR */
    for (int i = 0; i < 1; i++) press(KEY_PRESS);
    open_(); run(1000); part(10, 0, 1e-6); run(2500); shot("phase"); for (int i = 0; i < 5; i++) press(KEY_PRESS);
    open_(); run(1000); part(888, 0, 100e-9); run(2500); shot("esr_big"); open_(); run(1000); part(0.0888, 0, 100e-6); run(2500); shot("esr_small");
    /* closed jaws are a small resistance, not a coil or a capacitor */
    open_(); run(1000); part(0, 0, 0); run(3000); look(M_AUTO, 0); CHECK(got.kind == V_FIX && got.base[0] == 'm' && shown < 3 && freq() == F_1K, "short: %g %s f%u", shown, got.base, (unsigned)freq()); shot("short");
    /* fixed frequency, hint, ends of the list */
    open_(); run(1000); part(0.02, 0, 100e-12); press(KEY_IN); press(KEY_IN); run(2000); CHECK(freq() == F_1K, "fixed 1 kHz"); shot("hint"); press(KEY_IN); press(KEY_IN); press(KEY_IN); run(100); CHECK(freq() == F_10K, "10 kHz");
    for (int i = 0; i < 5; i++) press(KEY_OUT);
    /* hold */
    run(3000); press(KEY_M); shot("hold"); memcpy(keep, lcd, sizeof lcd); part(5, 0, 0); run(2500); CHECK(!memcmp(keep, lcd, sizeof lcd), "held picture changed"); press(KEY_M); run(2500); CHECK(memcmp(keep, lcd, sizeof lcd), "hold ended"); 
    /* modes */
    part(100, 0, 0); press(KEY_PRESS); run(1500); shot("mode_r"); press(KEY_PRESS); run(1500); shot("mode_c_wrong"); press(KEY_PRESS); part(1, 10e-3, 0); run(2500); shot("mode_l"); press(KEY_PRESS); run(500); shot("diode_none"); open_(); run(500); shot("diode_open");
    for (int q = 0; q < 2; q++) { extern void ui_test_diode(const diode_t *); diode_t d = { DIODE_OK, (int8_t)(q ? -1 : 1), { 172, 204, 233 }, 4.7f, 245, 120, 0.2f }; ui_test_diode(&d); shot(q ? "diode_minus" : "diode_plus"); }

    press(KEY_PRESS); run(500); shot("cont_open"); uint32_t b = beeps; part(1, 0, 0); run(500); CHECK(beeps > b, "continuity is silent"); shot("cont_on"); part(60, 0, 0); run(500); b = beeps; run(300); CHECK(beeps == b, "60 ohm beeps"); shot("cont_off"); open_(); press(KEY_PRESS); run(300);
    }
    if (what == 2) {
    /* menu: values change at once, stored once on the way out */
    uint32_t w = writes; raw = KEY_M; run(600); shot("hold_menu"); run(300); raw = 0; run(50); CHECK(ui_page() == PG_MENU, "menu"); shot("menu"); press(KEY_PRESS); shot("menu_edit"); press(KEY_OUT); CHECK(!set_now.level, "level"); press(KEY_M);
    for (int i = 0; i < 9; i++) press(KEY_IN);
    press(KEY_PRESS); press(KEY_OUT); CHECK(light == 80, "brightness %u", (unsigned)light); press(KEY_PRESS); press(KEY_IN); press(KEY_PRESS); press(KEY_IN); shot("menu_light"); press(KEY_PRESS); press(KEY_IN); press(KEY_PRESS); CHECK(rot == 1, "turned"); shot("menu_end");
    press(KEY_OUT); press(KEY_OUT); press(KEY_OUT); press(KEY_PRESS); CHECK(ui_page() == PG_ABOUT, "about: page %u", (unsigned)ui_page()); shot("about"); press(KEY_M); CHECK(writes == w, "written too early"); press(KEY_M); CHECK(ui_page() == PG_MAIN && writes == w + 1, "stored: %u", (unsigned)(writes - w)); shot("stored_light");
    longp(KEY_M); press(KEY_M); CHECK(writes == w + 1, "nothing changed, nothing written");
    /* the next start has all of it */
    cal_t was = cal_now; settings_t s = set_now; memset(&cal_now, 0, sizeof cal_now); app_init(); CHECK(!memcmp(&was, &cal_now, sizeof was) && !memcmp(&s, &set_now, sizeof s) && rot == 1 && light == 80, "restart"); set_now.light = set_now.r180 = 0; ui_draw_now();
    /* direction of the wheel by the pins: normal, reversed in the menu, and both with the picture turned */
    for (int q = 0; q < 4; q++) { set_now.wheel = q & 1; set_now.r180 = q >> 1; uint32_t nx = (q == 0 || q == 3) ? KEY_OUT : KEY_IN; longp(KEY_M); raw = nx; run(40); raw = 0; run(40); raw = KEY_PRESS; run(40); raw = 0; run(40); uint8_t mo = set_now.model; raw = nx; run(40); raw = 0; run(40); CHECK(set_now.model == (mo + 1) % 3, "wheel %d: model %u -> %u", q, mo, set_now.model); set_now.model = mo; press(KEY_M); press(KEY_M); }
    set_now.wheel = 0; set_now.r180 = 0; longp(KEY_M); for (int i = 0; i < 12; i++) press(KEY_IN); shot("menu_wheel"); press(KEY_PRESS); CHECK(set_now.wheel == 1, "wheel in the menu"); shot("menu_wheel_rev"); press(KEY_OUT); press(KEY_IN); press(KEY_PRESS); CHECK(!set_now.wheel, "and back"); press(KEY_M); w = writes - 1; was = cal_now;
    /* a calibration that is broken off changes nothing */
    longp(KEY_M); for (int i = 0; i < 13; i++) press(KEY_IN);
    press(KEY_PRESS); press(KEY_PRESS); run(3000); CHECK(ui_page() == PG_CAL, "calibration"); press(KEY_M); CHECK(ui_page() == PG_MAIN && !memcmp(&was, &cal_now, sizeof was) && writes == w + 1, "broken off");
    /* the PC takes over and lets go */
    usb = true; run(1200); strcpy(in, "m 1 1 6"); part(100, 0, 0); run(1500); CHECK(cmd_remote() && out[0] == 'M', "readings for the PC: %s", out); run(3000); shot("pc"); usb = false; run(1500); CHECK(!cmd_remote(), "released"); run(1500); shot("after_pc");
    usb = true; strcpy(in, "m 1 1 6"); run(500); CHECK(cmd_remote(), "taken again"); uint32_t mo = beeps; press(KEY_M); run(1500); CHECK(!cmd_remote() && ui_page() == PG_MAIN && beeps == mo + 1, "a key takes it back"); shot("taken_back");
    strcpy(in, "key press"); run(50); CHECK(!cmd_remote() && !strncmp(out, "OK", 2), "key command"); usb = false; for (int i = 0; i < 5; i++) press(KEY_PRESS);
    /* power */
    CHECK(!offs, "off too early"); bat = 3280; run(5000); shot("low"); run(12000); CHECK(offs, "low battery"); bat = 4000; run(1500); offs = 0;
    open_(); set_now.off_min = 5; usb = true; run(1500); t_ms += 600000; run(1500); usb = false; run(5000); CHECK(!offs, "switched off right after a PC"); offs = 0; press(KEY_M); press(KEY_M); t_ms += 285000; run(5000); CHECK(!offs, "auto off too early"); run(12000); CHECK(offs, "auto off");
    press(KEY_M); press(KEY_M); offs = 0; part(100, 0, 0); for (int i = 0; i < 31; i++) { t_ms += 9000; run(1000); } CHECK(!offs, "off with a part in the jaws"); longp(KEY_POWER); CHECK(offs, "power key");
    }
    if (what == 3) {
    /* nearest value: every border between two neighbours, every decade */
    static const int e[] = { 10, 11, 12, 13, 15, 16, 18, 20, 22, 24, 27, 30, 33, 36, 39, 43, 47, 51, 56, 62, 68, 75, 82, 91, 100 };
    for (int d = -14; d < 8; d++) for (int st = 1; st < 3; st++) for (int i = 0; i + st < 25; i += st) { double a = e[i] * pow(10, d), b = e[i + st] * pow(10, d), m = sqrt(a * b);
        CHECK(fabs(eseries((float)(m * 0.9999), st == 1) / a - 1) < 1e-5 && fabs(eseries((float)(m * 1.0001), st == 1) / b - 1) < 1e-5, "E value at %g", m); }
    /* compare */
    /* the last value stays, grey, with its frequency; replaced by the next part; cleared by a key and by the setting */
    { extern uint8_t ui_test_view(lcr_view *); lcr_view a, k; part(0.02, 0, 100e-12); run(4000); ui_test_view(&a); shot("keep_on"); open_(); uint32_t b = beeps; run(2000); ui_test_view(&k); shot("keep_open");
      CHECK(a.settled && k.mant == a.mant && k.e10 == a.e10 && k.word == W_LAST && !k.settled && k.fidx == F_10K && freq() == F_1K && beeps == b, "kept: %d %d f%u", a.mant, k.mant, k.fidx);
      part(100, 0, 0); run(2500); ui_test_view(&k); CHECK(k.fidx == F_1K && k.settled && !k.grey && k.word == W_NONE, "next part"); shot("keep_next"); open_(); run(800); press(KEY_POWER); run(800); ui_test_view(&k); shot("keep_cmp"); CHECK(k.sec[1].kind == S_ENG && k.sec[1].mant == 1000 && k.sec[1].e10 == -1, "compare with the released part: %d e%d", k.sec[1].mant, k.sec[1].e10); press(KEY_POWER);
      part(100, 0, 0); run(2500); open_(); run(800); press(KEY_IN); run(800); ui_test_view(&k); CHECK(k.kind == V_NONE, "cleared by a key"); press(KEY_OUT); set_now.no_keep = 1; part(100, 0, 0); run(2500); open_(); run(800); ui_test_view(&k); CHECK(k.kind == V_NONE && k.word == W_OPEN, "switched off"); set_now.no_keep = 0;
      part(100, 0, 0); run(150); open_(); run(1000); ui_test_view(&k); CHECK(k.kind == V_NONE, "a short touch is not kept");
      part(100, 0, 0); run(2500); open_(); run(800); part(47, 0, 0); run(1000); open_(); run(800); ui_test_view(&k); CHECK(k.kind == V_NONE || k.mant / 10 == 470, "the value of the part before last: %d", k.mant);
      part(100, 0, 0); run(2500); open_(); run(800); part(47, 0, 0); run(60); open_(); run(800); ui_test_view(&k); CHECK(k.kind == V_NUM && k.mant == 1000, "lost by a bounce: %d", k.mant); press(KEY_IN); press(KEY_OUT); run(500); }
    press(KEY_POWER); run(300); shot("cmp_none"); part(4650, 0, 0); run(3000); press(KEY_POWER); run(3000); shot("cmp_pass"); part(5400, 0, 0); uint32_t b = beeps; run(3000); CHECK(beeps == b + 1, "verdict: %u beeps", (unsigned)(beeps - b)); shot("cmp_fail");
    part(4700 * 1.049, 0, 0); run(3000); shot("cmp_edge_in"); part(4700 * 1.052, 0, 0); run(3000); shot("cmp_edge_out"); part(0.02, 0, 98.7e-9); run(3500); shot("cmp_other"); open_(); run(1000); shot("cmp_open"); press(KEY_POWER); part(0.02, 0, 98.7e-9); run(3000); press(KEY_POWER); run(3000); shot("cmp_c"); part(0.02, 0, 80e-12); run(4000); shot("cmp_c_far"); press(KEY_POWER); run(100); shot("cmp_off"); part(100, 0, 0); run(3000); press(KEY_POWER); run(3000); part(9000, 0, 0); run(3000); shot("cmp_high"); set_now.ref = REF_MEASURED; press(KEY_POWER); part(4650, 0, 0); run(3000); press(KEY_POWER); part(4555, 0, 0); run(3000); shot("cmp_measured"); set_now.ref = REF_SERIES; press(KEY_POWER);
    /* zero: other jaws than at the calibration, 8 mohm and 0.3 pF more */
    uint32_t w = writes; cal_t was = cal_now; open_(); run(1000); unit.co += 0.3e-12; unit.zs_r += 0.008; raw = KEY_PRESS; run(600); shot("hold_zero"); run(400); raw = 0; run(300); CHECK(ui_page() == PG_ZERO, "zero"); shot("zero_open");
    b = beeps; for (int i = 0; i < 100 && ui_page() == PG_ZERO; i++) run(200); CHECK(ui_page() == PG_ZERO_ASK && beeps == b + 1, "page %u", (unsigned)ui_page()); shot("zero_open_done"); CHECK(!memcmp(&was, &cal_now, sizeof was) && writes == w, "changed too early"); press(KEY_PRESS); CHECK(ui_page() == PG_MAIN && writes == w + 1, "kept");
    CHECK(fabs((cal_now.f[F_10K].yo.im - was.f[F_10K].yo.im) / 6.2832e4 - 0.3e-12) < 0.02e-12, "stray %g", (cal_now.f[F_10K].yo.im - was.f[F_10K].yo.im) / 6.2832e4);
    part(0, 0, 0); run(1000); longp(KEY_PRESS); for (int i = 0; i < 100 && ui_page() == PG_ZERO; i++) run(200); shot("zero_closed_done"); press(KEY_PRESS); CHECK(writes == w + 2 && fabsf(cal_now.f[F_1K].zs.re - was.f[F_1K].zs.re - 0.008f) < 0.0005f, "series %g", cal_now.f[F_1K].zs.re - was.f[F_1K].zs.re);
    for (int q = 0; q < 2; q++) for (int f = 0; f < 3; f++) { meas_t m; derived_t dv; part(q ? 0.02 : 0.1, 0, q ? 10e-12 : 0); meas_init(&cal_now); meas_force_range(-1); meas_set((uint32_t)f, meas_amp[f][1], 16); for (int k = 0; k < 3; ) { frontend_run(); meas_step(); if (meas_result(&m)) k++; }
        derive(&dv, m.z, sig_freq[f].hz); double val = q ? dv.cp / 10e-12 : dv.rs / 0.1; CHECK(fabs(val - 1) < (q ? f == 0 ? 0.08 : 0.01 : 0.01), "after the zero: %s f%d %.4f", q ? "10 pF" : "0.1 ohm", f, val); }
    was = cal_now; set_now.level = 1; ui_init();
    /* discard, a part between the tips, jaws that move, cancel */
    longp(KEY_PRESS); part(47, 0, 0); run(1500); 
    open_(); run(500); press(KEY_M); press(KEY_M); part(47, 0, 0); run(1000); longp(KEY_PRESS); run(1500); CHECK(ui_page() == PG_ERROR, "a part must be refused: %u", (unsigned)ui_page()); shot("zero_part"); press(KEY_M);
    part(0, 0, 0); run(800); longp(KEY_PRESS); run(600); part(0.05, 0, 0); run(4000); CHECK(ui_page() == PG_ERROR, "moved jaws: %u", (unsigned)ui_page()); shot("zero_moved"); press(KEY_M);
    part(0, 0, 0); run(800); longp(KEY_PRESS); run(300); press(KEY_M); CHECK(ui_page() == PG_MAIN, "cancelled"); longp(KEY_PRESS); for (int i = 0; i < 100 && ui_page() == PG_ZERO; i++) run(200); press(KEY_OUT); shot("zero_discard"); press(KEY_PRESS); CHECK(ui_page() == PG_MAIN && !memcmp(&was, &cal_now, sizeof was) && writes == w + 2, "discarded");
    }
    if (what == 4) {                                /* the clock: free 0.6 % fast, trimmed 0.05 % slow */
    off_free = 0.0060; off_trim = -0.0005; uint32_t w = writes;
    CHECK(clock_ratio() == 1, "nothing known"); usb = true; longp(KEY_M); run(8000); CHECK(set_now.clk == 0 && writes == w, "not under a menu"); press(KEY_M);
    run(3000); CHECK(abs(set_now.clk - 600) <= 1 && writes == w + 1, "free %d, writes %u", set_now.clk, (unsigned)(writes - w)); run(4000); CHECK(fabs(clock_ratio() - 0.9995) < 3e-5, "trimmed %.6f", clock_ratio());
    run(30000); CHECK(writes == w + 1 && trimmed, "once"); usb = false; run(300); CHECK(!trimmed && fabs(clock_ratio() - 1.006) < 2e-5, "free %.6f", clock_ratio());
    /* the part is simulated at the nominal frequency: the shown value is that much smaller */
    for (int q = 0; q < 2; q++) { part(q ? 1 : 0.02, q ? 100e-6 : 0, q ? 0 : 98.7e-9); run(4000); lcr_view v = got; (void)v; shot(q ? "clock_l" : "clock_c"); open_(); run(800); }
    usb = true; run(12000); CHECK(writes == w + 1, "learned once a start");
    off_free = 0.0062; app_init(); CHECK(set_now.clk == 600, "stored"); run(12000); CHECK(writes == w + 1 && set_now.clk == 600, "0.02 %% is not worth a write: %d", set_now.clk);
    off_free = 0.0040; set_now.tol = 20; cal_now.f[0].k[0].re += 1; app_init(); set_now.tol = 20; run(12000); CHECK(writes == w + 2 && set_now.clk == 400, "learned again: %d", set_now.clk); app_init(); CHECK(set_now.tol == 5 && set_now.clk == 400, "only this value is written");
    /* the only record is of version 3, without the clock */
    { uint32_t *q = 0; for (int i = 0; i < 2; i++) { uint32_t *k = (uint32_t *)(void *)page_[i]; if (!q || k[3] > q[3]) q = k; } uint32_t v3[512]; memset(v3, 0xFF, sizeof v3); uint32_t n = 4 + sizeof(cal_t) / 4 + 3, crc = ~0u; memcpy(v3, q, n * 4); v3[1] = 3; v3[2] = 4 * (n + 1);
      for (uint32_t i = 0; i < n; i++) { crc ^= v3[i]; for (int k = 0; k < 32; k++) crc = crc >> 1 ^ (0xEDB88320u & -(crc & 1)); } v3[n] = ~crc; memset(page_, 0xFF, sizeof page_); memcpy(page_[0], v3, 2048);
      app_init(); CHECK(set_now.clk == 0 && set_now.tol == 5 && cal_now.level == 1, "record of version 3"); w = writes; run(12000); CHECK(writes == w + 1 && set_now.clk == 400, "stored over a record of version 3: %d", set_now.clk); app_init(); CHECK(set_now.clk == 400, "and read"); w = writes - 2; }
    /* the PC works: nothing until it lets go */
    off_free = -0.012; app_init(); strcpy(in, "m 1 1 6"); run(10000); CHECK(cmd_remote() && writes == w + 2, "the PC works"); strcpy(in, "run"); run(5000); CHECK(set_now.clk == -1200 && writes == w + 3, "%d", set_now.clk);
    }
    printf("work %d: %d checks, %d failed\n", what, checks, fails);
    return fails != 0;
}
