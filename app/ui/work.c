#include "work.h"
#include "show.h"
#include "cmd.h"
#include "keys.h"
#include "fmt.h"
#include "inst.h"
#include "store.h"
#include "calrun.h"
#include "zero.h"
#include "eseries.h"
#include "version.h"
#include "fn_fonts.h"
#include <string.h>

#define OHM "\xCE\xA9"
#define OPS_N 224
static uint16_t strip[FN_STRIP_BYTES / 2];
static fn_op ops[OPS_N];
static fn_ctx ctx;
static uint8_t page, dirty;                         /* dirty 1: something changed, 2: draw everything */
uint32_t ui_page(void) { return page; }

/* ------------------------------------------------------------------ main screen: state */
static lcr_view view;
static show_t show;
static uint8_t mode, fset, freq, held_on, picked;   /* fset: 0 = automatic, 1..3 */
static bool away;                                   /* the PC measures */
static float z_ref;                                 /* |Z| the automatic frequency was chosen for */
static cmp_t cmp;                                   /* compare: what with */
static struct { bool on, shown; uint8_t other; float z; lcr_view v; cmp_t part; } last;      /* the last settled reading; shown: it stands on the screen with open jaws */
static uint32_t alive, note_end;                    /* last key or part in the jaws */

static void beep(uint32_t ms) { if (set_now.sound) hal_beep(ms); }
static void note(const char *s) { view.note = s; note_end = hal_ms() + 3000; dirty |= 1; }

static void measure(uint32_t f)
{
    freq = (uint8_t)f;
    meas_init(&cal_now); meas_force_range(-1);
    meas_set(f, meas_amp[f][set_now.level], MEAS_NORMAL);
}
static void start(void)                             /* measuring for the mode, from the beginning */
{
    show_reset(&show); picked = 0; last.on = last.shown = false;
    view.mode = mode; view.lidx = set_now.level; view.word = W_NONE; view.settled = 0; view.kind = V_NONE; view.nd = 4; view.label = 0; view.grey = 0;
    view.base = mode == M_C ? "F" : mode == M_L ? "H" : mode == M_DIODE ? "V" : OHM;
    memset(view.sec, 0, sizeof view.sec);
    if (cmp.q && mode < M_DIODE) show_compare(&show, &view, &cmp, set_now.tol);
    sig_stop();
    if (mode == M_DIODE) { view.fauto = 1; view.fidx = F_100; diode_start(); }
    else if (mode == M_CONT) { view.fauto = 1; view.fidx = F_1K; cont_start(set_now.beep_ohm); }
    else { view.fauto = !fset; measure(fset ? fset - 1u : F_1K); view.fidx = freq; }
    dirty |= 1;
}

static void show_last(void)                         /* drawn dim, with LAST and what to do next */
{
    uint8_t p = view.power, lb = view.lowbox, h = view.held;
    const char *n = view.note, *hn = view.held_name; uint16_t hf = view.held_frac256;
    view = last.v;
    view.power = p; view.lowbox = lb; view.held = h; view.note = n; view.held_name = hn; view.held_frac256 = hf;
    view.word = W_LAST; view.settled = 0; view.grey = 0;
    show_reset(&show); last.shown = true; dirty |= 1;
}

static void main_reading(const meas_t *m)
{
    static bool was_settled;
    if (!show_is_open(m)) {
        alive = hal_ms();
        float z = cmag(m->z);
        /* one clean reading of something else, or two in a row: another part, the old value is gone; a single bad one can be the jaws opening */
        if (last.on && (last.shown || last.other || z > 1.1f * last.z || 1.1f * z < last.z)) {
            last.other = (uint8_t)(last.other + (m->quality & (Q_NOISY | Q_OVERLOAD | Q_LOST | Q_DROPPED) ? 1 : 2));
            if (last.other >= 2) last.on = false;
        }
        if (last.shown) { last.shown = false; view.fidx = freq; }
        uint32_t best = show_best_freq(m);
        if (!fset) {                                /* once per part; a part changed without open jaws in between is seen by its |Z| */
            if (picked && m->freq == freq && z_ref > 0 && (z > 3 * z_ref || 3 * z < z_ref)) picked = 0;
            if (!picked) { picked = 1; z_ref = 0; if (best != freq) { measure(best); view.fidx = freq; dirty |= 1; return; } }
            if (!(z_ref > 0)) z_ref = z;
        }
        if (show_meas(&show, &view, m, mode, set_now.model, hal_ms())) dirty |= 1;
        if (cmp.q) { uint32_t w = show_compare(&show, &view, &cmp, set_now.tol); if (w) { if (view.word != w) dirty |= 1; view.word = (uint8_t)w; } }
        if (fset && best != freq && view.word == W_NONE) view.word = best > freq ? W_F_UP : W_F_DOWN;
        if (view.settled) { last.on = true; last.other = 0; last.z = z; last.v = view; last.part = (cmp_t){ show.quantity, show.value }; }
    } else {
        picked = 0;
        last.other = 0;
        if (set_now.no_keep) last.on = false;
        if (last.on) { if (!last.shown) show_last(); }
        else {
            if (show_meas(&show, &view, m, mode, set_now.model, hal_ms())) dirty |= 1;
            if (cmp.q) show_compare(&show, &view, &cmp, set_now.tol);
        }
        if (!fset && freq != F_1K) { measure(F_1K); if (!last.shown) view.fidx = freq; dirty |= 1; }
    }
    if (view.settled && !was_settled) {
        bool pass = view.word == W_PASS, judged = cmp.q && (pass || view.word == W_FAIL);
        beep(judged && set_now.verdict == (pass ? VERDICT_PASS : VERDICT_FAIL) ? 250 : 15);
    }
    was_settled = view.settled;
}

static void main_step(void)
{
    meas_t m; diode_t d; bool on = false, got = false; float ohm = 0;
    if (mode == M_DIODE) {
        if (diode_step(&d)) { if (d.kind != DIODE_NONE) alive = hal_ms(); if (!held_on) { lcr_view old = view; show_diode(&view, &d); if (memcmp(&old, &view, sizeof old)) dirty |= 1; } }
    } else if (mode == M_CONT) {
        while (cont_step(&on, &ohm)) got = true;
        if (got) {
            if (on) { alive = hal_ms(); hal_beep(60); } else if (view.word == W_BEEP) hal_beep(0);
            if (!held_on && show_cont(&show, &view, on, ohm, set_now.beep_ohm, hal_ms())) dirty |= 1;
        }
    } else { meas_step(); if (meas_result(&m) && !held_on) main_reading(&m); }
}

static void compare(void)
{
    if (mode >= M_DIODE || held_on) return;
    if (cmp.q) { cmp.q = QU_NONE; start(); note("Compare off"); return; }
    cmp_t p = last.shown ? last.part : (cmp_t){ show.quantity, show.open ? 0 : show.value };         /* the part just released will do */
    if (!(p.ref > 0)) { note("Clamp a part first"); return; }
    cmp.ref = set_now.ref == REF_MEASURED ? p.ref : eseries(p.ref, p.q == QU_R);
    cmp.q = p.q;
    start();
}

static void main_key(uint32_t e)
{
    if (e == KEY_POWER) { compare(); return; }
    bool in = e == KEY_IN, out = e == KEY_OUT;
    if (held_on && (e == KEY_M || in || out || e == KEY_PRESS)) { held_on = 0; start(); if (e == KEY_M) return; }
    if (in || out) {
        if (mode >= M_DIODE) return;
        uint8_t n = in ? (uint8_t)(fset < 3 ? fset + 1 : 3) : (uint8_t)(fset ? fset - 1 : 0);
        if (n != fset) { fset = n; start(); }
    } else if (e == KEY_PRESS) { mode = (uint8_t)((mode + 1) % M_N); hal_beep(0); start(); }
    else if (e == KEY_M && !view.lowbox) { held_on = 1; hal_beep(0); view.word = W_HOLD; dirty |= 1; }
}

/* ------------------------------------------------------------------ menu */
enum { MI_LEVEL, MI_MODEL, MI_TOL, MI_REF, MI_VERDICT, MI_KEEP, MI_BEEP, MI_SOUND, MI_OFF, MI_BRIGHT, MI_THEME, MI_ROTATE, MI_WHEEL, MI_CAL, MI_ABOUT, MI_N };
static lcr_item item[MI_N];
static lcr_menu menu = { "Menu", item, MI_N, 0, 0, 0, 0 };
static settings_t before;
static const uint8_t BEEPS[] = { 10, 30, 100 }, OFFS[] = { 5, 10, 30, 0 }, TOLS[] = { 1, 2, 5, 10, 20 }, BRIGHTS[] = { 20, 40, 60, 80, 100 };
static uint8_t at(const uint8_t *a, uint8_t n, uint8_t v) { for (uint8_t i = 0; i < n; i++) if (a[i] == v) return i; return 0; }
#define AT(a, v) at(a, sizeof a, v)

static void menu_fill(void)
{
    static const char *const lv[] = { "0.3 V", "0.5 V" }, *const mo[] = { "Auto", "Series", "Parallel" }, *const bp[] = { "10 " OHM, "30 " OHM, "100 " OHM },
        *const off[] = { "5 min", "10 min", "30 min", "Never" }, *const br[] = { "20 %", "40 %", "60 %", "80 %", "100 %" }, *const th[] = { "Dark", "Light" };
    item[MI_LEVEL] = (lcr_item){ "Test level", lv[set_now.level], 0, 0 };
    item[MI_MODEL] = (lcr_item){ "Model", mo[set_now.model], 0, 0 };
    static const char *const to[] = { "\xC2\xB1" "1 %", "\xC2\xB1" "2 %", "\xC2\xB1" "5 %", "\xC2\xB1" "10 %", "\xC2\xB1" "20 %" }, *const re[] = { "E value", "Measured" }, *const ve[] = { "Off", "Pass", "Fail" };
    item[MI_TOL] = (lcr_item){ "Tolerance", to[AT(TOLS, set_now.tol)], 0, 0 };
    item[MI_REF] = (lcr_item){ "Compare with", re[set_now.ref], 0, 0 };
    item[MI_VERDICT] = (lcr_item){ "Long beep on", ve[set_now.verdict], 0, 0 };
    item[MI_KEEP] = (lcr_item){ "Keep last value", set_now.no_keep ? "Off" : "On", 0, (uint8_t)(set_now.no_keep ? 1 : 2) };
    item[MI_BEEP] = (lcr_item){ "Continuity below", bp[AT(BEEPS, set_now.beep_ohm)], 0, 0 };
    item[MI_SOUND] = (lcr_item){ "Sounds", set_now.sound ? "On" : "Off", 0, (uint8_t)(set_now.sound ? 2 : 1) };
    item[MI_OFF] = (lcr_item){ "Power off after", off[AT(OFFS, set_now.off_min)], 0, 0 };
    item[MI_BRIGHT] = (lcr_item){ "Brightness", br[AT(BRIGHTS, set_now.bright)], 0, 0 };
    item[MI_THEME] = (lcr_item){ "Theme", th[set_now.light], 0, 0 };
    item[MI_ROTATE] = (lcr_item){ "Turn by 180\xC2\xB0", set_now.r180 ? "On" : "Off", 0, (uint8_t)(set_now.r180 ? 2 : 1) };
    item[MI_WHEEL] = (lcr_item){ "Wheel", set_now.wheel ? "Reversed" : "Normal", 0, 0 };
    item[MI_CAL] = (lcr_item){ "Calibration", 0, 1, 0 };
    item[MI_ABOUT] = (lcr_item){ "About", 0, 1, 0 };
    menu.edit_value = item[menu.focus].value;
}
static uint8_t turn(uint8_t i, uint8_t n, int d) { return (uint8_t)(d > 0 ? (i + 1 < n ? i + 1 : i) : (i ? i - 1 : 0)); }
static void change(int d)
{
    switch (menu.focus) {
    case MI_LEVEL: set_now.level = turn(set_now.level, 2, d); break;
    case MI_MODEL: set_now.model = turn(set_now.model, MODEL_N, d); break;
    case MI_TOL: set_now.tol = TOLS[turn(AT(TOLS, set_now.tol), sizeof TOLS, d)]; break;
    case MI_REF: set_now.ref = turn(set_now.ref, 2, d); break;
    case MI_VERDICT: set_now.verdict = turn(set_now.verdict, 3, d); break;
    case MI_BEEP: set_now.beep_ohm = BEEPS[turn(AT(BEEPS, set_now.beep_ohm), sizeof BEEPS, d)]; break;
    case MI_OFF: set_now.off_min = OFFS[turn(AT(OFFS, set_now.off_min), sizeof OFFS, d)]; break;
    case MI_BRIGHT: set_now.bright = BRIGHTS[turn(AT(BRIGHTS, set_now.bright), sizeof BRIGHTS, d)]; hal_backlight(set_now.bright); break;
    case MI_THEME: set_now.light = turn(set_now.light, 2, d); dirty |= 2; break;
    default: break;
    }
}
static lcr_err err;
static void error(const char *title, const char *why) { err = (lcr_err){ title, why, "Any key: close" }; page = PG_ERROR; beep(300); dirty |= 1; }
static const char *store_why(uint32_t r) { return r == STORE_LOW_BATTERY ? "The battery is too low. Charge it first." : "Writing failed. The last stored data stay."; }

static void to_main(void) { page = PG_MAIN; held_on = 0; alive = hal_ms(); start(); }
/* changed settings are stored once, on the way out */
static void leave_menu(void)
{
    menu.edit = 0;
    to_main();
    if (!memcmp(&before, &set_now, sizeof before)) return;
    sig_stop();
    uint32_t r = store_save(&cal_now, &set_now);
    start();
    if (r != STORE_OK) error("Settings not stored", store_why(r)); else note("Settings stored");
}
static void open_menu(void) { page = PG_MENU; menu.focus = menu.first = menu.edit = 0; before = set_now; sig_stop(); hal_beep(0); menu_fill(); dirty |= 1; }

static lcr_ask ask;
static lcr_item about[4];
static char t_bat[12], t_cal[24];
static void menu_key(uint32_t e)
{
    int d = e == KEY_IN ? 1 : e == KEY_OUT ? -1 : 0;
    if (e == (KEY_M | KEY_LONG)) { leave_menu(); return; }
    if (menu.edit) { if (d) change(d); else if (e == KEY_PRESS || e == KEY_M) menu.edit = 0; }
    else if (d) {
        menu.focus = turn(menu.focus, MI_N, d);
        if (menu.focus < menu.first) menu.first = menu.focus;
        if (menu.focus >= menu.first + 4) menu.first = (uint8_t)(menu.focus - 3);
    } else if (e == KEY_M) { leave_menu(); return; }
    else if (e == KEY_PRESS) {
        if (menu.focus == MI_SOUND) set_now.sound ^= 1;
        else if (menu.focus == MI_KEEP) set_now.no_keep ^= 1;
        else if (menu.focus == MI_WHEEL) set_now.wheel ^= 1;       /* by the press: turning would change its own direction */
        else if (menu.focus == MI_ROTATE) { set_now.r180 ^= 1; dirty |= 2; }
        else if (menu.focus == MI_CAL) { ask = (lcr_ask){ "New calibration?", "Have 100 " OHM " and 10 k" OHM " resistors ready.", { "Cancel", "Start" }, 1 }; page = PG_ASK_CAL; }
        else if (menu.focus == MI_ABOUT) page = PG_ABOUT;
        else menu.edit = 1;
    }
    menu_fill();
    dirty |= 1;
}
static void about_fill(void)
{
    out_t o; uint32_t mv = hal_battery_mv();
    out_init(&o, t_bat, sizeof t_bat); out_int(&o, mv / 1000); out_char(&o, '.'); out_int(&o, mv / 100 % 10); out_int(&o, mv / 10 % 10); out_str(&o, " V");
    out_init(&o, t_cal, sizeof t_cal);
    if (cal_now.level) { out_str(&o, "own, record "); out_int(&o, store_seq()); } else out_str(&o, "none");
    about[0] = (lcr_item){ "Firmware", FW_VERSION, 0, 0 }; about[1] = (lcr_item){ "Calibration", t_cal, 0, 0 };
    about[2] = (lcr_item){ "Battery", t_bat, 0, 0 }; about[3] = (lcr_item){ "PC link", hal_usb_open() ? "open" : hal_usb_mounted() ? "ready" : "no cable", 0, 0 };
}
static lcr_page about_page = { "About", "M: back", about, 4, 0, 0, { 0, 0 }, 0, 0 };

/* ------------------------------------------------------------------ calibration: every step starts by itself when the right part sits still */
static struct { uint8_t step, ready, running, release, fails; } cal;
static lcr_task task;
static char t_right[8], t_line[40], t_more[60];
static cal_t cal_new;

static void cal_live(void) { cal.running = 0; cal.ready = 0; meas_init(&cal_now); meas_force_range(-1); meas_set(F_1K, meas_amp[F_1K][1], MEAS_NORMAL); }
static bool cal_fits(const meas_t *m)
{
    float z = cmag(m->z);
    if (m->quality & (Q_OVERLOAD | Q_LOST)) return false;
    if (cal.step == CAL_OPEN) return show_is_open(m);
    if (cal.step == CAL_SHORT) return z < 0.4f;
    float r = cal.step == CAL_R100 ? 100 : 10000;
    return fabsf(z / r - 1) < 0.07f && fabsf(m->z.im) < 0.05f * z;
}
static void cal_text(void)
{
    static const char *const l1[] = { "Open the jaws", "Close the jaws", "Clamp 100 " OHM, "Clamp 10 k" OHM };
    out_t o;
    out_init(&o, t_right, sizeof t_right); out_int(&o, cal.step + 1); out_str(&o, " of 4");
    task.title = "Calibration"; task.right = t_right; task.line1 = l1[cal.step]; task.now_label = "Now"; task.now_base = OHM;
    task.line2 = cal.running ? "Hold still" : cal.fails ? "Contact moved: once more" : cal.step == CAL_OPEN ? "No part between the tips" : "Starts by itself";
    if (cal.step == CAL_R100 && calrun_clamps() && !cal.running) {
        task.line1 = cal.release ? "Release the part" : "Clamp 100 " OHM " again";
        out_init(&o, t_line, sizeof t_line); out_str(&o, "Contact "); out_int(&o, calrun_clamps() + 1); out_str(&o, ", best counts");
        task.line2 = t_line;
    }
    task.prog = cal.running ? "Measuring" : 0;
    task.percent = cal.running ? (uint8_t)calrun_percent() : 0;
}
const lcr_task *ui_task(void) { return &task; }
const lcr_ask *ui_ask(void) { return &ask; }
static void cal_begin(void)
{
    memset(&cal, 0, sizeof cal); memset(&task, 0, sizeof task); task.now_e10 = 127; task.now_mant = -1;
    calrun_begin(); page = PG_CAL; cal_live(); cal_text(); dirty |= 1;
}
static void cal_finish(void)
{
    sig_stop();
    if (!calrun_solve(&cal_new, 100, 0)) { error("Calibration failed", "The steps do not fit together. The old one stays."); return; }
    out_t o;
    out_init(&o, t_more, sizeof t_more);
    if (cal_now.level) {
        float p = (cal_new.f[F_1K].k[0].re / cal_now.f[F_1K].k[0].re - 1) * 10000;
        int32_t n = (int32_t)(p + (p < 0 ? -0.5f : 0.5f)), a = n < 0 ? -n : n;
        out_str(&o, "Change of the scale: "); out_str(&o, n < 0 ? "\xE2\x88\x92" : "+"); out_int(&o, a / 100); out_char(&o, '.'); out_int(&o, a / 10 % 10); out_int(&o, a % 10); out_str(&o, " %");
    } else out_str(&o, "The first one of this instrument.");
    ask = (lcr_ask){ "Save calibration?", t_more, { "Discard", "Save" }, 1 };
    page = PG_ASK_SAVE; dirty |= 1;
}
static void cal_step(void)
{
    meas_t m;
    alive = hal_ms();
    if (cal.running) {
        uint32_t s = calrun_step(), p = calrun_percent();
        if (s == CAL_BUSY) { if (p / 4 != task.percent / 4u) { cal_text(); dirty |= 1; } return; }
        if (s == CAL_DONE) {
            cal.fails = 0;
            hal_beep(80);                           /* also with the sounds off: the user is holding a part and waits for this */
            if (cal.step == CAL_R100 && !calrun_clamped()) cal.release = 1;
            else if (++cal.step == CAL_STEPS) { cal_finish(); return; }
        } else { cal.fails = 1; hal_beep(300); }
        cal_live(); cal_text(); dirty |= 1;
        return;
    }
    meas_step();
    if (!meas_result(&m)) return;
    bool open = show_is_open(&m), fits = cal_fits(&m);
    if (open) cal.release = 0;
    cal.ready = fits && !cal.release ? (uint8_t)(cal.ready + 1) : 0;
    task.now_mant = -1; task.now_e10 = 127;
    if (!open) {
        lcr_view v; show_t s; memset(&v, 0, sizeof v); show_reset(&s);
        show_meas(&s, &v, &m, M_R, 1, hal_ms());
        if (v.kind == V_FIX) { task.now_mant = v.mant; task.now_e10 = -4; } else { task.now_mant = v.mant; task.now_e10 = v.e10; }
    }
    task.chip = cal.release ? 0 : fits ? "OK" : open || cal.step == CAL_OPEN ? 0 : "WRONG"; task.chip_kind = fits ? FN_CHIP_OK : FN_CHIP_WARN;
    if (cal.ready >= 3) { cal.running = 1; calrun_start(cal.step); }
    cal_text(); dirty |= 1;
}

/* ------------------------------------------------------------------ zero: wheel held on the main screen */
static lcr_item z_row[2];
static lcr_page z_page = { "Zero", 0, z_row, 2, 0, 0, { "Discard", "Keep" }, 2, 1 };
static char z_text[2][16];
static void zero_text(void)
{
    task.title = "Zero"; task.right = "M: cancel"; task.now_label = 0; task.prog = "Measuring"; task.percent = (uint8_t)zero_percent();
    task.line1 = !task.percent ? "Open or closed?" : zero_is_open() ? "Open jaws" : "Closed jaws";
    task.line2 = "Hold still";
}
static void zero_begin(void)
{
    if (mode >= M_DIODE) return;
    memset(&task, 0, sizeof task); view.held = 0; held_on = 0;
    sig_stop(); zero_start(); page = PG_ZERO; zero_text(); dirty |= 1;
}
static void milli(char *b, float v, const char *unit, bool sign)    /* 12.3 mohm, 0.46 pF: v in hundredths of the unit */
{
    out_t o; int32_t n = (int32_t)(v + (v < 0 ? -0.5f : 0.5f)), a = n < 0 ? -n : n;
    out_init(&o, b, 16); if (n < 0) out_str(&o, "\xE2\x88\x92"); else if (sign) out_char(&o, '+');
    out_int(&o, a / 100); out_char(&o, '.'); out_int(&o, a / 10 % 10); out_int(&o, a % 10); out_char(&o, ' '); out_str(&o, unit);
}
static void zero_run(void)
{
    alive = hal_ms();
    uint32_t s = zero_step();
    if (s == ZERO_BUSY) { if (zero_percent() != task.percent) { zero_text(); dirty |= 1; } return; }
    if (s == ZERO_NEITHER) { error("Zero not done", "Jaws must be open or closed, without a part."); return; }
    if (s == ZERO_MOVED) { error("Zero not done", "The jaws moved. Hold them still and try again."); return; }
    zero_t z;
    zero_result(&z, &cal_new);
    float k = z.open ? 1e14f : 1e5f; const char *u = z.open ? "pF" : "m" OHM;
    milli(z_text[0], z.value * k, u, false); milli(z_text[1], z.change * k, u, true);
    z_row[0] = (lcr_item){ z.open ? "Open: stray C" : "Closed: R", z_text[0], 0, 0 }; z_row[1] = (lcr_item){ "Change", z_text[1], 0, 0 };
    z_page.focus = 1; page = PG_ZERO_ASK; hal_beep(80); dirty |= 1;
}

/* ------------------------------------------------------------------ keys, power, drawing */
static void key(uint32_t e)
{
    alive = hal_ms();
    if ((set_now.r180 != 0) == (set_now.wheel != 0) && (e == KEY_IN || e == KEY_OUT)) e ^= KEY_IN | KEY_OUT;     /* from here on IN = next, right */
    if (e == (KEY_POWER | KEY_LONG)) { hal_off(); return; }
    if (view.note) { view.note = 0; dirty |= 1; }
    if (away) { cmd_release(); return; }              /* a key takes the instrument back; it does nothing else */
    switch (page) {
    case PG_MAIN: if (e == (KEY_M | KEY_LONG)) open_menu(); else if (e == (KEY_PRESS | KEY_LONG)) zero_begin(); else main_key(e); break;
    case PG_MENU: menu_key(e); break;
    case PG_ABOUT: if (e == (KEY_M | KEY_LONG)) leave_menu(); else if (e == KEY_M || e == KEY_PRESS) { page = PG_MENU; dirty |= 1; } break;
    case PG_ASK_CAL: case PG_ASK_SAVE:
        if (e == KEY_IN || e == KEY_OUT) { ask.focus = e == KEY_IN; dirty |= 1; break; }
        if (e != KEY_PRESS && e != KEY_M && e != (KEY_M | KEY_LONG)) break;
        if (e != KEY_PRESS || !ask.focus) { if (page == PG_ASK_CAL) { page = PG_MENU; dirty |= 1; } else { to_main(); note("Old calibration stays"); } break; }
        if (page == PG_ASK_CAL) cal_begin();
        else {
            uint32_t r = store_save(&cal_new, &set_now);
            cal_now = cal_new;                      /* in use even if it could not be stored */
            to_main();
            if (r != STORE_OK) error("Not stored", store_why(r)); else note("Calibration stored");
        }
        break;
    case PG_CAL: if (e == KEY_M || e == (KEY_M | KEY_LONG)) { sig_stop(); to_main(); note("Old calibration stays"); } break;
    case PG_ZERO: if (e == KEY_M || e == (KEY_M | KEY_LONG)) to_main(); break;
    case PG_ZERO_ASK:
        if (e == KEY_IN || e == KEY_OUT) { z_page.focus = e == KEY_IN; dirty |= 1; break; }
        if (e != KEY_PRESS && e != KEY_M && e != (KEY_M | KEY_LONG)) break;
        if (e != KEY_PRESS || !z_page.focus) { to_main(); note("Zero not changed"); break; }
        {
            sig_stop();
            uint32_t r = store_save(&cal_new, &set_now);
            cal_now = cal_new; to_main();
            if (r != STORE_OK) error("Not stored", store_why(r)); else note("Zero stored");
        }
        break;
    default: to_main(); break;
    }
}

/* a held key names its long action after 300 ms, it acts at 800 ms */
static void holding(void)
{
    static uint32_t t0, was; static bool armed;
    uint32_t k = hal_keys_raw(), t = hal_ms();
    if (!k) armed = true;                           /* the press that switched the instrument on does not count */
    if (k != was) { was = k; t0 = t; }
    bool on = armed && page == PG_MAIN && !away && (k == KEY_M || k == KEY_POWER || (k == KEY_PRESS && mode < M_DIODE)) && t - t0 >= 300 && t - t0 < KEY_LONG_MS + 100;
    uint16_t f = on ? (uint16_t)(t - t0 >= 800 ? 256 : (t - t0 - 300) * 256 / 500 / 16 * 16) : 0;
    const char *n = k == KEY_M ? "Hold: menu" : k == KEY_PRESS ? "Hold: zero" : "Hold: power off";
    if (on != view.held || (on && (f != view.held_frac256 || n != view.held_name))) { view.held = on; view.held_frac256 = f; view.held_name = n; dirty |= 1; }
}

static void power(void)
{
    static uint32_t t; static uint8_t low;
    uint32_t now = hal_ms();
    if (now - t < 1000) return;
    t = now;
    uint32_t mv = hal_battery_mv();
    bool usb = hal_usb_mounted();
    uint8_t p = away || hal_usb_open() ? B_PC : mv && mv < 3500 ? B_LOW : B_OK;
    if (p != view.power) { view.power = p; dirty |= 1; }
    if (page == PG_ABOUT) dirty |= 1;
    if (!usb && mv && mv <= 3300) {                 /* three seconds in a row, then ten more to read the notice */
        if (low < 3) low++;
        else if (!view.lowbox) { view.lowbox = 10; if (page != PG_MAIN && page != PG_CAL && page != PG_ZERO) to_main(); dirty |= 1; }
        else if (!--view.lowbox) { hal_off(); return; }
        else { hal_beep(60); dirty |= 1; }
    } else { low = 0; if (view.lowbox) { view.lowbox = 0; dirty |= 1; } }
    if (usb) alive = now;                           /* the time runs from the moment the PC is gone */
    if (set_now.off_min && !usb && now - alive > set_now.off_min * 60000u) hal_off();
}

static fn_draw_fn screen(void **state)
{
    switch (page) {
    case PG_MENU: *state = &menu; return lcr_menu_screen;
    case PG_ABOUT: about_fill(); *state = &about_page; return lcr_page_screen;
    case PG_ASK_CAL: case PG_ASK_SAVE: *state = &ask; return lcr_ask_screen;
    case PG_CAL: case PG_ZERO: *state = &task; return lcr_task_screen;
    case PG_ZERO_ASK: *state = &z_page; return lcr_page_screen;
    case PG_ERROR: *state = &err; return lcr_err_screen;
    default: *state = &view; return lcr_main;
    }
}
static void send(void *u, int x, int y, int w, int h, const uint16_t *px) { (void)u; hal_wdt_feed(); hal_lcd_write(x, y, w, h, px); }
static fn_config config(fn_op *o, uint16_t n, ui_send_fn f)
{
    return (fn_config){ 240, 135, FN_CLASS_X, set_now.light ? FN_LIGHT : FN_DARK, strip, sizeof strip / 2, o, n, f, 0,
        { &fn_font_text15, &fn_font_text17, &fn_font_text20, 0, &fn_font_num46, 0 } };
}
void ui_shot(ui_send_fn f)
{
    static fn_ctx c;
    fn_config cfg = config(0, 0, f);
    void *st; fn_draw_fn s = screen(&st);
    fn_init(&c, &cfg);
    fn_frame(&c, s, st);
}
void ui_draw_now(void)
{
    static uint8_t rot = 255;
    fn_config cfg = config(ops, OPS_N, send);
    void *st; fn_draw_fn f = screen(&st);
    if (rot != set_now.r180) { rot = set_now.r180; hal_lcd_rotate(rot); }
    fn_init(&ctx, &cfg);
    fn_frame(&ctx, f, st);
    dirty = 0;
}

void ui_init(void)
{
    memset(&view, 0, sizeof view); view.layout = LAY_A;
    mode = M_AUTO; fset = 0; page = PG_MAIN; away = false; alive = hal_ms();
    start();
    ui_draw_now();
    hal_backlight(set_now.bright);
}

void ui_step(void)
{
    uint32_t e;
    while ((e = hal_key_event()) != 0) key(e);
    if (ui_state.key) { e = ui_state.key; ui_state.key = 0; key(e); }
    if (cmd_remote() != away) {
        away = !away;
        if (away) { hal_beep(0); page = PG_MAIN; held_on = 0; show_reset(&show); view.kind = V_NONE; view.label = 0; view.word = W_NONE; view.settled = 0; memset(view.sec, 0, sizeof view.sec); view.power = B_PC; dirty |= 1; }
        else to_main();
    }
    holding();
    power();
    if (view.note && (int32_t)(hal_ms() - note_end) >= 0) { view.note = 0; dirty |= 1; }
    if (!away) { if (page == PG_MAIN) main_step(); else if (page == PG_CAL) cal_step(); else if (page == PG_ZERO) zero_run(); }
    if (ui_state.lcd == LCD_LOAD) dirty |= 2;
    if (!dirty || ui_state.lcd == LCD_QUIET) return;
    if (dirty & 2) { ui_draw_now(); return; }
    void *st; fn_draw_fn f = screen(&st);
    dirty = 0;
    fn_update(&ctx, f, st);
}

#ifdef LCR_CHECK                                    /* PC: the simulated front end has no diode */
void ui_test_diode(const diode_t *d);
uint8_t ui_test_view(lcr_view *v);
uint8_t ui_test_view(lcr_view *v) { *v = view; return page; }
void ui_test_diode(const diode_t *d) { show_diode(&view, d); ui_draw_now(); }
#endif
