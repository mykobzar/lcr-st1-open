#include "cmd.h"
#include "clock.h"
#include "fmt.h"
#include "version.h"
#include "calrun.h"
#include "derive.h"
#include "probe.h"
#include "store.h"
#include "keys.h"
#include "work.h"
#include <math.h>
#include <string.h>

ui_state_t ui_state = { LCD_NORMAL, 1, 0 };
static bool cap_wait;
static uint32_t cap_halves;
static enum { RUN_NONE, RUN_MEAS, RUN_CAL, RUN_DIODE, RUN_CONT } core_run;
static bool remote;                                 /* the PC has the generator and the sampler, the screens wait */

static void send(out_t *o) { out_str(o, "\r\n"); hal_usb_write(o->p, o->n); }
void out_path(char *t, sig_step_t s) { t[0] = s.ch ? 'V' : 'I'; t[1] = (char)('0' + s.gain); t[2] = 0; }

static char *word(char **p)
{
    char *s = *p;
    while (*s == ' ') s++;
    char *e = s;
    while (*e && *e != ' ') e++;
    if (*e) *e++ = 0;
    *p = e;
    return *s ? s : 0;
}
static bool num(char **p, uint32_t max, uint32_t *v)
{
    char *w = word(p);
    uint32_t x = 0;
    if (!w || strlen(w) > 6) return false;
    for (; *w; w++) { if (*w < '0' || *w > '9') return false; x = x * 10 + (uint32_t)(*w - '0'); }
    if (x > max) return false;
    *v = x;
    return true;
}
static bool path(char *w, sig_step_t *s)
{
    if (!w || (w[0] != 'V' && w[0] != 'I') || w[1] < '0' || w[1] > '7' || w[2]) return false;
    *s = (sig_step_t){ w[0] == 'V', (uint8_t)(w[1] - '0') };
    return true;
}

static void state(out_t *o)
{
    char t[4];
    out_path(t, sig_path());
    out_kv(o, "freq", sig_freq[sig_set.freq].hz); out_kv(o, "amp", sig_set.amp); out_kv(o, "range", sig_set.range);
    out_str(o, " path="); out_str(o, t);
    out_kv(o, "adc", sig_freq[sig_set.freq].adc_ticks); out_kv(o, "ns", sig_freq[sig_set.freq].ns);
}

/* the picture of the screen: "S x y w h", then lines of runs, colour (4 hex digits, RGB565) and length (2), at the end "E sum=" */
static uint32_t shot_sum;
static bool shot_ok;
static void shot_send(void *u, int x, int y, int w, int h, const uint16_t *px)
{
    char b[140];
    out_t o;
    (void)u;
    out_init(&o, b, sizeof b);
    out_char(&o, 'S'); out_char(&o, ' '); out_int(&o, x); out_char(&o, ' '); out_int(&o, y); out_char(&o, ' '); out_int(&o, w); out_char(&o, ' '); out_int(&o, h);
    out_str(&o, "\r\n");
    for (uint32_t i = 0, n = (uint32_t)(w * h), run; i < n; i += run) {
        run = 1;
        while (i + run < n && px[i + run] == px[i] && run < 255) run++;
        if (o.n > 120) { out_str(&o, "\r\n"); if (shot_ok) shot_ok = hal_usb_write(o.p, o.n); out_init(&o, b, sizeof b); hal_wdt_feed(); }
        out_hex(&o, px[i], 4); out_hex(&o, run, 2);
        shot_sum += px[i] * run;
    }
    out_str(&o, "\r\n");
    if (shot_ok) shot_ok = hal_usb_write(o.p, o.n);
    hal_wdt_feed();
}

static void rest(void) { sig_pga((sig_step_t){ 1, 0 }); sig_start(F_1K, 1000, 1); }     /* about half of the full level, 10 kohm source */
void cmd_release(void) { core_run = RUN_NONE; cap_wait = false; sig_stop(); meas_force_range(-1); remote = false; }

void cmd_line(char *line)
{
    char b[320], *p = line, *w = word(&p);
    uint32_t v = 0, x = 0, y = 0;
    bool ok = false;
    out_t o;
    if (!w) return;
    out_init(&o, b, sizeof b);
    out_str(&o, "OK");
    const char *err = 0;
    /* these take the measuring part away from the screens; "run" or closing the port gives it back */
    static const char *const users[] = { "set", "path", "blk", "stop", "raw", "adc", "m", "dio", "cont", "cal" };
    for (uint32_t i = 0; i < sizeof users / sizeof *users; i++) if (!remote && !strcmp(w, users[i])) { remote = true; sig_stop(); rest(); }
    static const char *const raw_users[] = { "set", "path", "blk", "stop", "raw" };
    for (uint32_t i = 0; i < sizeof raw_users / sizeof *raw_users; i++) if (!strcmp(w, raw_users[i])) core_run = RUN_NONE;
    if (!strcmp(w, "id")) {
        ok = true;
        out_str(&o, " " FW_PRODUCT " " FW_VERSION); out_kv(&o, "cap", SIG_CAP); out_kv(&o, "half", SIG_HALF); out_kv(&o, "scale", SIG_SCALE);
    } else if (!strcmp(w, "st")) {
        ok = true;
        state(&o);
        out_kv(&o, "ms", hal_ms()); out_kv(&o, "bat", hal_battery_mv()); out_kv(&o, "keys", hal_keys_raw());
        out_kv(&o, "lost", sig_lost()); out_kv(&o, "dropped", sig_dropped()); out_kv(&o, "reset", hal_reset_cause());
        out_kv(&o, "trim", hal_usb_trim_state()); out_kv(&o, "bl", set_now.bright); out_kv(&o, "lcd", ui_state.lcd); out_kv(&o, "remote", remote);
        out_kv(&o, "clk", (int32_t)lrintf((clock_ratio() - 1) * 1e6f)); out_kv(&o, "free", set_now.clk * 10);      /* ppm: now, and without a PC */
    } else if (!strcmp(w, "set")) {                 /* set <freq index> <amplitude, DAC codes> <range> */
        if ((ok = num(&p, F_N - 1, &v) && num(&p, 2047, &x) && num(&p, 1, &y) && !word(&p))) { sig_start(v, x, y); cap_wait = false; state(&o); }
    } else if (!strcmp(w, "path")) {
        sig_step_t s;
        if ((ok = path(word(&p), &s) && !word(&p))) { sig_pga(s); cap_wait = false; state(&o); }
    } else if (!strcmp(w, "blk")) {                 /* blk <halves> <skip> <path>... : endless blocks, one line each */
        sig_step_t s[SIG_STEPS];
        uint32_t n = 0;
        char *q;
        ok = num(&p, 64, &v) && num(&p, 16, &x) && v && !(v & 1);
        while (ok && (q = word(&p))) ok = n < SIG_STEPS && path(q, &s[n++]);
        if ((ok = ok && n)) { cap_wait = false; sig_run(s, n, v, x); }
    } else if (!strcmp(w, "stop")) { ok = true; sig_stop(); cap_wait = false; out_kv(&o, "lost", sig_lost()); out_kv(&o, "dropped", sig_dropped()); }
    else if (!strcmp(w, "raw")) {                   /* raw <halves> [<path> <after halves>] */
        sig_step_t s;
        ok = num(&p, SIG_CAP_HALVES, &v) && v;
        char *q = ok ? word(&p) : 0;
        if (q) ok = path(q, &s) && num(&p, v - 1, &x) && x && !word(&p);
        if (ok) { ok = sig_capture(v, q ? &s : 0, x); cap_wait = ok; cap_halves = v; }
    } else if (!strcmp(w, "bl")) { if ((ok = num(&p, 100, &v) && !word(&p))) { set_now.bright = (uint8_t)(v < 10 ? 10 : v); hal_backlight(v); } }
    else if (!strcmp(w, "lcd")) { if ((ok = num(&p, LCD_LOAD, &v) && !word(&p))) ui_state.lcd = (uint8_t)v; }
    else if (!strcmp(w, "shot")) {
        if (word(&p)) { out_init(&o, b, sizeof b); }
        else { shot_sum = 0; shot_ok = true; ui_shot(shot_send); if (!shot_ok) return; out_init(&o, b, sizeof b); out_str(&o, "E"); out_kv(&o, "sum", shot_sum); send(&o); return; }
    }
    else if (!strcmp(w, "run")) { if ((ok = !word(&p))) cmd_release(); }
    else if (!strcmp(w, "key")) {                   /* key in|out|press|m|menu|zero|compare: as if pressed; the PC cannot switch the instrument off */
        static const struct { const char *name; uint16_t e; } k[] = { { "in", KEY_IN }, { "out", KEY_OUT }, { "press", KEY_PRESS }, { "m", KEY_M }, { "menu", KEY_M | KEY_LONG }, { "zero", KEY_PRESS | KEY_LONG }, { "compare", KEY_POWER } };
        char *q = word(&p);
        for (uint32_t i = 0; q && i < sizeof k / sizeof *k; i++) if (!strcmp(q, k[i].name) && !word(&p)) { ok = true; ui_state.key = k[i].e; }
    }
    else if (!strcmp(w, "adc")) { if ((ok = num(&p, 7, &v) && num(&p, 1, &x) && !word(&p))) { sig_stop(); core_run = RUN_NONE; hal_sig_adc(v, x); } }
    else if (!strcmp(w, "trim")) { if ((ok = num(&p, 1, &v) && !word(&p))) hal_usb_trim(v); }
    else if (!strcmp(w, "clk")) {                   /* clk <frames>: 48 MHz ticks in that many ms of the PC's clock */
        if ((ok = num(&p, 1500, &v) && v && !word(&p))) { out_kv(&o, "frames", v); out_kv(&o, "ticks", hal_clock_ticks(v)); out_kv(&o, "trim", hal_usb_trim_state()); }
    }
    else if (!strcmp(w, "m")) {                     /* m <freq> <level> <groups> [<range>]: endless readings */
        ok = num(&p, F_N - 1, &v) && num(&p, LEVEL_N - 1, &x) && num(&p, MEAS_GROUPS, &y) && y >= 4;
        char *q = ok ? word(&p) : 0;
        if (q) ok = (*q == '0' || *q == '1') && !q[1] && !word(&p);
        if (ok) { sig_stop(); cap_wait = false; meas_init(&cal_now); meas_force_range(q ? *q - '0' : -1); meas_set(v, meas_amp[v][x], y); core_run = RUN_MEAS; }
    } else if (!strcmp(w, "dio")) {                 /* endless diode results */
        if ((ok = !word(&p))) { cap_wait = false; diode_start(); core_run = RUN_DIODE; }
    } else if (!strcmp(w, "cont")) {                /* cont <ohm>: continuity, a line per change of state */
        if ((ok = num(&p, 100, &v) && v && !word(&p))) { cap_wait = false; cont_start((float)v); core_run = RUN_CONT; }
    } else if (!strcmp(w, "cal")) {                 /* cal open|short|r100|r10k, cal solve <ohm> <ohm or 0>, cal reset */
        static const char *const st[CAL_STEPS] = { "open", "short", "r100", "r10k" };
        char *q = word(&p);
        for (uint32_t i = 0; q && i < CAL_STEPS; i++) if (!strcmp(q, st[i]) && !word(&p)) { ok = true; cap_wait = false; core_run = RUN_CAL; calrun_start(i); }
        if (q && !strcmp(q, "solve") && core_run != RUN_CAL && num(&p, 200, &v) && num(&p, 20000, &x)) { core_run = RUN_NONE; sig_stop(); ok = calrun_solve(&cal_now, (float)v, (float)x); }
        if (q && !strcmp(q, "reset")) { ok = true; core_run = RUN_NONE; sig_stop(); cal_nominal(&cal_now); calrun_begin(); }
        if (q && (!strcmp(q, "save") || !strcmp(q, "load")) && !word(&p)) {      /* save: the one command that writes flash */
            core_run = RUN_NONE; sig_stop();
            uint32_t r = *q == 's' ? store_save(&cal_now, &set_now) : store_load(&cal_now, &set_now);
            ok = r == STORE_OK;
            if (!ok) { static const char *const why[] = { "", "empty", "bad", "battery", "write" }; err = why[r]; }
        }
        out_kv(&o, "level", cal_now.level); out_kv(&o, "steps", calrun_done()); out_kv(&o, "record", store_seq());
    }
    if (!ok) { out_init(&o, b, sizeof b); out_str(&o, "ERR"); if (err) { out_char(&o, ' '); out_str(&o, err); } }
    send(&o);
}

static void send_block(const sig_block_t *k)
{
    char b[180], t[4];
    out_t o;
    out_init(&o, b, sizeof b);
    out_path(t, k->set);
    out_str(&o, "B "); out_int(&o, k->seq); out_char(&o, ' '); out_str(&o, t);
    const int64_t v[] = { k->first, k->halves, k->re, k->im, k->sx, (int64_t)k->sxx, k->min, k->max };
    for (uint32_t i = 0; i < sizeof v / sizeof *v; i++) { out_char(&o, ' '); out_int(&o, v[i]); }
    send(&o);
}

static void send_capture(uint32_t n)
{
    char b[64 * 3 + 8];
    uint32_t sum = 0;
    out_t o;
    out_init(&o, b, sizeof b);
    out_str(&o, "R"); out_kv(&o, "n", n); out_kv(&o, "first", sig_capinfo.first); out_kv(&o, "lost", sig_capinfo.lost);
    out_kv(&o, "sw_from", sig_capinfo.sw_from); out_kv(&o, "sw_to", sig_capinfo.sw_to);
    send(&o);
    for (uint32_t i = 0; i < n; i += 64) {
        hal_wdt_feed();
        out_init(&o, b, sizeof b);
        for (uint32_t k = i; k < i + 64; k++) { out_hex(&o, sig_cap[k], 3); sum += sig_cap[k]; }
        out_str(&o, "\r\n");
        if (!hal_usb_write(o.p, o.n)) return;       /* the PC went away */
    }
    out_init(&o, b, sizeof b);
    out_str(&o, "E"); out_kv(&o, "sum", sum);
    send(&o);
}

bool cmd_remote(void) { return remote; }

static void send_reading(const meas_t *m)           /* M seq freq range gv gi groups kept quality mre mim zre zim se v ez */
{
    char b[220];
    out_t o;
    out_init(&o, b, sizeof b);
    out_str(&o, "M");
    const uint32_t n[] = { m->seq, m->freq, m->range, m->gv, m->gi, m->groups, m->kept, m->quality };
    const float x[] = { m->m.re, m->m.im, m->z.re, m->z.im, m->se, m->v, m->ez };
    for (uint32_t i = 0; i < sizeof n / sizeof *n; i++) { out_char(&o, ' '); out_int(&o, n[i]); }
    for (uint32_t i = 0; i < sizeof x / sizeof *x; i++) { out_char(&o, ' '); out_flt(&o, x[i]); }
    send(&o);
}

static void core_poll(void)
{
    meas_t m;
    if (core_run == RUN_MEAS) { meas_step(); if (meas_result(&m) && hal_usb_open()) send_reading(&m); }
    else if (core_run == RUN_DIODE) {
        diode_t d;
        if (!diode_step(&d) || !hal_usb_open()) return;
        char b[160];
        out_t o;
        out_init(&o, b, sizeof b);
        out_str(&o, "D "); out_int(&o, d.kind); out_char(&o, ' '); out_int(&o, d.pol);      /* D kind pol mV(0.3 1 3 mA) peak-mA peak-mV rate rest */
        const float x[] = { d.mv[0], d.mv[1], d.mv[2], d.pk_ma, d.pk_mv, d.rate, d.rest };
        for (uint32_t i = 0; i < sizeof x / sizeof *x; i++) { out_char(&o, ' '); out_flt(&o, x[i]); }
        send(&o);
    } else if (core_run == RUN_CONT) {
        static bool was;
        bool on;
        float r;
        while (cont_step(&on, &r)) if (on != was) {
            was = on;
            char b[60];
            out_t o;
            out_init(&o, b, sizeof b);
            out_str(&o, on ? "T on " : "T off "); out_flt(&o, r);
            send(&o);
        }
    } else if (core_run == RUN_CAL) {
        uint32_t s = calrun_step();
        if (s == CAL_BUSY) return;
        core_run = RUN_NONE;
        char b[110];
        out_t o;
        out_init(&o, b, sizeof b);
        out_str(&o, s == CAL_DONE ? "C done" : s == CAL_BAD_PART ? "C wrong part" : "C unsteady"); out_kv(&o, "steps", calrun_done()); out_kv(&o, "clamps", calrun_clamps());
        out_kv(&o, "spread_ppm", calrun_clamps() < 2 ? 0 : (uint32_t)(calrun_spread() * 1e6f)); out_kv(&o, "enough", calrun_clamped());
        send(&o);
    }
}

void cmd_poll(void)
{
    if (remote && !hal_usb_open()) cmd_release();
    if (!remote) return;
    if (core_run != RUN_NONE) { core_poll(); return; }
    sig_block_t b;
    while (hal_usb_room() >= 200 && sig_block(&b)) send_block(&b);
    if (cap_wait && sig_captured()) { cap_wait = false; send_capture(cap_halves * SIG_HALF); }
}
