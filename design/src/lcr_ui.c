/* LCR-ST1 user interface: the screens.  Drawn only with the FNIRSI style library (tiles on black, colours
   by role, numbers in fixed cells).  No state is kept or changed here. */
#include "lcr_ui.h"
#include "fn_fonts.h"
#include "lcr_icons.h"

#define W 240
#define H 135
#define X0 4
#define G 4
#define FW (W - 2 * X0)                                             /* 232: width of the tiles */
#define OHM "\xCE\xA9"
#define MICRO "\xC2\xB5"
#define UP "\xE2\x86\x91"
#define DOWN "\xE2\x86\x93"

#define T17(c) ((c)->cfg.font[FN_F_TEXT17])
#define T20(c) ((c)->cfg.font[FN_F_TEXT20])
#define N37(c) ((c)->cfg.font[FN_F_NUM37])
#define N46(c) ((c)->cfg.font[FN_F_NUM46])
#define N55(c) ((c)->cfg.font[FN_F_NUM55])

static const char *const MODE[M_N] = {"AUTO", "R", "C", "L", "DIODE", "CONT"};
static const char *const FREQ[3] = {"100 Hz", "1 kHz", "10 kHz"};
static const char *const LEVEL[2] = {"0.3 V", "0.5 V"};

/* prefix + base unit in a buffer of the caller */
static const char *unit_str(char *buf, const char *pre, const char *base)
{
    int i = 0;
    while (pre && *pre && i < 6) buf[i++] = *pre++;
    while (base && *base && i < 10) buf[i++] = *base++;
    buf[i] = 0; return buf;
}

/* ---- the state word: one fixed place, one word ---- */
static void word_chip(fn_ctx *c, int x, int y, int w, int h, int word, const fn_font_t *f)
{
    static const char *const TXT[] = {0, "HOLD", "OPEN", "PASS", "FAIL", "BEEP", UP " f", DOWN " f", UP " V", "RANGE", "LAST"};
    static const uint8_t KIND[] = {0, FN_CHIP_WARN, FN_CHIP_INFO, FN_CHIP_OK, FN_CHIP_ERROR, FN_CHIP_OK, FN_CHIP_WARN, FN_CHIP_WARN, FN_CHIP_WARN, FN_CHIP_WARN, FN_CHIP_WARN};
    if (word == W_NONE || word > W_LAST) return;
    if (fn_text_width(f, TXT[word]) > w - 4) f = c->cfg.font[FN_F_TEXT15] ? c->cfg.font[FN_F_TEXT15] : f;
    fn_chip(c, x, y, w, h, TXT[word], (fn_chip_kind)KIND[word], f);
}

/* ---- the power place: battery sign, LOW, charging, PC link ---- */
static void power_tile(fn_ctx *c, int x, int y, int w, int h, int power)
{
    fn_role bg = power == B_LOW ? FN_ERROR : power == B_CHARGE ? FN_OK : power == B_PC ? FN_SEL : FN_ZONE1;
    fn_role fg = power == B_OK ? FN_TEXT2 : power == B_PC ? FN_ON_SEL : FN_ON_STATE;
    fn_tile(c, x, y, w, h, bg);
    if (power == B_PC) fn_label(c, T17(c), x + w / 2, y, h, "PC", fg, bg, FN_CENTER, 0);
    else fn_icon(c, &fn_icon_battery, x + (w - fn_icon_battery.w) / 2, y + (h - fn_icon_battery.h) / 2, fg);
}

/* ---- main value: digits in fixed cells, unit on the same baseline, the place of the widest unit is kept ---- */
static void main_value(fn_ctx *c, const lcr_view *v, const fn_font_t *f, int xr, int y, fn_role bg)
{
    fn_numval n; char u[12]; int nd = v->nd ? v->nd : 4;
    if (v->kind == V_NONE) { fn_fmt_dashes(&n, nd, nd); n.unit = v->base; }
    else if (v->kind == V_OL) { fn_fmt_ol(&n, nd); n.unit = v->base; }
    else if (v->kind == V_FIX) { fn_fmt_fixed(&n, v->mant, nd - v->e10, v->e10, 1); n.unit = v->base; n.grey = v->grey; }
    else { const char *pre = fn_fmt_eng(&n, v->mant, v->e10, nd, 0); n.unit = unit_str(u, pre, v->base); n.grey = v->grey; }
    fn_big(c, f, xr, y, &n, "m" OHM, v->kind == V_NONE || v->word == W_LAST ? FN_TEXT_OFF : FN_TEXT, v->word == W_LAST ? FN_TEXT_OFF : FN_TEXT2, bg, 0);
}

/* PC checks count here what is drawn over something else; nothing in the firmware */
#ifdef LCR_CHECK
int lcr_overlaps;
#define APART(left_end, right_start) do { if ((right_start) < (left_end) + 2) lcr_overlaps++; } while (0)
#else
#define APART(left_end, right_start) do { (void)(left_end); (void)(right_start); } while (0)
#endif

/* ---- helper value: label at the left, value at the right in the 20 px face ---- */
static void sec_tile(fn_ctx *c, int x, int y, int w, int h, const lcr_sec *s, const char *widest)
{
    const fn_font_t *lf = T17(c), *vf = T20(c); fn_numval n; fn_numfmt nf; char u[12]; int pad = c->z->pad;
    fn_tile(c, x, y, w, h, FN_ZONE1);
    if (!s || s->kind == S_NONE) return;
    int le = x + pad + (s->label ? fn_text_width(lf, s->label) : 0);
    if (s->label) fn_text(c, lf, x + pad, fn_base(lf, vf, y, h), s->label, FN_TEXT2, FN_ZONE1, FN_LEFT);
    fn_numfmt_init(&nf, vf, FN_TEXT, FN_ZONE1);
    if (s->kind == S_TEXT) {
        APART(le, x + w - pad - fn_text_width(vf, s->text));
        fn_label(c, vf, x + w - pad, y, h, s->text, FN_TEXT, FN_ZONE1, FN_RIGHT, 0); return; }
    if (s->kind == S_ENG) {
        int nd = s->nd ? s->nd : 3;
        if (s->e10 == 127) { fn_fmt_dashes(&n, nd, nd); n.unit = s->base; }
        else { const char *pre = fn_fmt_eng(&n, s->mant, s->e10, nd, 0); n.unit = unit_str(u, pre, s->base); }
        nf.unit_w = (int16_t)fn_text_width(vf, widest ? widest : s->e10 == 127 && s->base ? s->base : "m" OHM);
    } else {
        fn_fmt_fixed(&n, s->counts, s->ints, s->frac, 1); n.unit = s->unit; nf.sign = s->sign;
        nf.unit_w = (int16_t)fn_text_width(vf, s->unit);
        if (s->unit && (unsigned char)s->unit[0] == 0xC2 && (unsigned char)s->unit[1] == 0xB0) nf.gap = 1;      /* the degree sign stands at its number */
    }
    le -= fn_num(c, &nf, x + w - pad, fn_ty(vf, y, h), &n);
    APART(le, 0);
}

/* ---- the lowest row: two helpers, or the name of the long action while a key is held, or a notice ---- */
static void low_row(fn_ctx *c, const lcr_view *v, int x, int y, int w, int h, int wl)
{
    if (v->held) {                                                  /* style: the tile names the long action after 300 ms, it acts at 800 ms */
        int bw = (int)((long)w * v->held_frac256 / 256) / 4 * 4;
        fn_tile(c, x, y, w, h, FN_EDIT);
        fn_label(c, T20(c), x + w / 2, y, h - 4, v->held_name, FN_ON_EDIT, FN_EDIT, FN_CENTER, 0);
        fn_fill(c, x, y + h - 4, bw < 4 ? 4 : bw, 4, FN_ACCENT);
    } else if (v->note) {
        fn_tile(c, x, y, w, h, FN_ZONE2); fn_label(c, T20(c), x + w / 2, y, h, v->note, FN_TEXT, FN_ZONE2, FN_CENTER, 0);
    } else {
        sec_tile(c, x, y, wl, h, &v->sec[0], 0); sec_tile(c, x + wl + G, y, w - wl - G, h, &v->sec[1], 0);
    }
}

static void lowbox(fn_ctx *c, const lcr_view *v, int x, int y, int w, int h)
{
    fn_numval n; fn_numfmt nf; const fn_font_t *f = T20(c);
    fn_tile(c, x, y, w, h, FN_ERROR);
    fn_text(c, f, x + 12, y + h / 2 - 24, "Battery low", FN_ON_STATE, FN_ERROR, FN_LEFT);
    fn_text(c, T17(c), x + 12, y + h / 2 + 6, "Power off in", FN_ON_STATE, FN_ERROR, FN_LEFT);
    fn_fmt_fixed(&n, v->lowbox, 2, 0, 1); n.unit = "s"; fn_numfmt_init(&nf, f, FN_ON_STATE, FN_ERROR); nf.ucol = FN_ON_STATE;
    fn_num(c, &nf, x + w - 12, y + h / 2 + 3, &n);
}

/* setting shown as a word: the lighter tile is what the user fixed, the quiet one is chosen by the instrument */
static void set_chip(fn_ctx *c, int x, int y, int w, int h, const char *s, int automatic, int selected)
{
    fn_chip(c, x, y, w, h, s, selected ? FN_CHIP_SEL : automatic ? FN_CHIP_QUIET : FN_CHIP_INFO, T17(c));
}

/* ================================================================================================ layout A: rows
   top row 24: mode, frequency, level, power;  main tile 64: label and state word at the left, 46 px digits;
   lowest row 32: two helpers */
static void main_a(fn_ctx *c, const lcr_view *v)
{
    int y1 = X0 + 24 + G, h1 = 64, y2 = y1 + h1 + G, h2 = 32;
    fn_role mid = c->cfg.theme == FN_DARK ? FN_BG : FN_ZONE1;       /* the value stands on black in the dark theme */
    if (v->word == W_LAST) fn_chip(c, X0, X0, 192, 24, "Clamp the next part", FN_CHIP_WARN, T17(c));       /* nothing is measured now: said in place of the settings */
    else {
        set_chip(c, X0, X0, 64, 24, v->mode == M_DIODE ? "" : MODE[v->mode], v->mode == M_AUTO, v->focus == 1);
        if (v->mode == M_DIODE) fn_icon(c, &icon_diode, X0 + (64 - icon_diode.w) / 2, X0 + (24 - icon_diode.h) / 2, FN_TEXT);
        set_chip(c, 72, X0, 68, 24, FREQ[v->fidx], v->fauto, v->focus == 2);
        set_chip(c, 144, X0, 52, 24, LEVEL[v->lidx], v->lauto, v->focus == 3);
    }
    power_tile(c, 200, X0, 36, 24, v->power);
    if (v->lowbox) lowbox(c, v, X0, y1, FW, h1);
    else {
        fn_tile(c, X0, y1, FW, h1, mid);
        if (v->label) fn_text(c, T20(c), X0 + 6, y1 + 9, v->label, FN_TEXT2, mid, FN_LEFT);
        word_chip(c, X0 + 4, y1 + 36, 52, 24, v->word, T17(c));
        if (v->settled) fn_fill(c, X0 + FW - 6 - 8, y1 + 6, 8, 8, FN_OK);
        main_value(c, v, N46(c), X0 + FW - 6, y1 + (h1 - 46) / 2, mid);
    }
    low_row(c, v, X0, y2, FW, h2, v->sec[0].sign == 1 ? 104 : 96);
}

/* ================================================================================================ layout B: side column
   (measured at the left, state and settings at the right)
   left: main tile 64 with 37 px digits, two helper rows of 28;  right: mode, frequency, level, state word */
static void main_b(fn_ctx *c, const lcr_view *v)
{
    int wl = 160, xr = X0 + wl + G, wr = FW - wl - G;
    set_chip(c, xr, 4, wr, 28, MODE[v->mode], v->mode == M_AUTO, v->focus == 1);
    set_chip(c, xr, 36, wr, 28, FREQ[v->fidx], v->fauto, v->focus == 2);
    set_chip(c, xr, 68, wr, 28, LEVEL[v->lidx], v->lauto, v->focus == 3);
    fn_tile(c, xr, 100, wr, 32, FN_ZONE1);
    word_chip(c, xr, 100, wr, 32, v->word, T20(c));
    if (v->lowbox) lowbox(c, v, X0, 4, wl, 64);
    else {
        fn_role pf = v->power == B_LOW ? FN_ERROR : v->power == B_CHARGE ? FN_OK : v->power == B_PC ? FN_ACCENT : FN_TEXT2;
        fn_tile(c, X0, 4, wl, 64, FN_ZONE1);
        if (v->label) fn_text(c, T17(c), X0 + 6, 4 + 5, v->label, FN_TEXT2, FN_ZONE1, FN_LEFT);
        if (v->settled) fn_fill(c, X0 + 44, 4 + 8, 8, 8, FN_OK);
        if (v->power == B_PC) fn_text(c, T17(c), X0 + wl - 6, 4 + 5, "PC", pf, FN_ZONE1, FN_RIGHT);
        else fn_icon(c, &fn_icon_battery, X0 + wl - 6 - 24, 4 + 6, pf);
        main_value(c, v, N37(c), X0 + wl - 6, 4 + 24, FN_ZONE1);
    }
    if (v->held || v->note) low_row(c, v, X0, 72, wl, 60, wl);
    else { sec_tile(c, X0, 72, wl, 28, &v->sec[0], 0); sec_tile(c, X0, 104, wl, 28, &v->sec[1], 0); }
}

/* ================================================================================================ layout C: glance
   one tile 92 high: settings as a quiet line of words, 55 px digits;  lowest row 32: two helpers */
static void main_c(fn_ctx *c, const lcr_view *v)
{
    int y1 = X0, h1 = 92, y2 = y1 + h1 + G, h2 = 32; const fn_font_t *f = T17(c);
    if (v->lowbox) lowbox(c, v, X0, y1, FW, h1);
    else {
        fn_tile(c, X0, y1, FW, h1, FN_ZONE1);
        fn_text(c, f, X0 + 6, y1 + 6, MODE[v->mode], v->mode == M_AUTO ? FN_TEXT2 : FN_TEXT, FN_ZONE1, FN_LEFT);
        fn_text(c, f, 70, y1 + 6, FREQ[v->fidx], v->fauto ? FN_TEXT2 : FN_TEXT, FN_ZONE1, FN_LEFT);
        fn_text(c, f, 134, y1 + 6, LEVEL[v->lidx], v->lauto ? FN_TEXT2 : FN_TEXT, FN_ZONE1, FN_LEFT);
        if (v->word != W_NONE) word_chip(c, X0 + FW - 4 - 52, y1 + 4, 52, 24, v->word, f);
        else if (v->power != B_OK) power_tile(c, X0 + FW - 4 - 36, y1 + 4, 36, 24, v->power);
        if (v->label) fn_text(c, T20(c), X0 + 6, y1 + 32, v->label, FN_TEXT2, FN_ZONE1, FN_LEFT);
        if (v->settled) fn_fill(c, X0 + 6, y1 + h1 - 6 - 8, 8, 8, FN_OK);
        main_value(c, v, N55(c), X0 + FW - 6, y1 + 32, FN_ZONE1);
    }
    low_row(c, v, X0, y2, FW, h2, 96);
}

void lcr_main(fn_ctx *c, void *view)
{
    const lcr_view *v = (const lcr_view *)view;
    if (v->layout == LAY_B) main_b(c, v); else if (v->layout == LAY_C) main_c(c, v); else main_a(c, v);
}

/* ================================================================================================ menu: title line, four rows of 26 px */
#define LIST_Y 28
#define LIST_ROW 26
#define LIST_N 4
static void title(fn_ctx *c, const char *s, const char *right)
{
    fn_label(c, T17(c), X0 + 6, 0, LIST_Y, s, FN_TEXT2, FN_BG, FN_LEFT, 0);
    if (right) fn_label(c, T17(c), W - X0 - 6, 0, LIST_Y, right, FN_TEXT2, FN_BG, FN_RIGHT, 0);
}

void lcr_menu_screen(fn_ctx *c, void *menu)
{
    const lcr_menu *m = (const lcr_menu *)menu; int i, wl = m->n > LIST_N ? FW - 8 : FW; fn_row_t r;
    title(c, m->title, m->edit ? "M: done" : "M: back");
    fn_tile(c, X0, LIST_Y, wl, LIST_N * LIST_ROW, FN_ZONE1);
    for (i = 0; i < LIST_N && m->first + i < m->n; i++) {
        const lcr_item *it = &m->item[m->first + i]; int sel = m->first + i == m->focus, y = LIST_Y + LIST_ROW * i;
        fn_row_init(&r, it->label); r.h = LIST_ROW; r.font = T17(c); r.nav = it->nav; r.toggle = it->toggle; r.value = it->value;
        if (it->toggle) { r.toggle_word = it->value; r.value = 0; }
        r.st = sel ? FN_ST_SEL : FN_ST_NORMAL;
        if (sel && m->edit) {                                       /* value in work: its field is light, the wheel changes it at once */
            const fn_font_t *f = T17(c); int vw = fn_text_width(f, m->edit_value) + 2 * 6 + 2 * 14, vx = X0 + wl - vw;
            r.value = 0; r.toggle = 0; r.nav = 0; fn_row(c, X0, y, wl, &r);
            fn_fill(c, vx, y, vw, LIST_ROW, FN_EDIT);
            fn_label(c, f, vx + 6, y, LIST_ROW, "\xE2\x80\xB9", FN_ON_EDIT, FN_EDIT, FN_LEFT, 0);
            fn_label(c, f, vx + vw - 6, y, LIST_ROW, "\xE2\x80\xBA", FN_ON_EDIT, FN_EDIT, FN_RIGHT, 0);
            fn_label(c, f, vx + vw / 2, y, LIST_ROW, m->edit_value, FN_ON_EDIT, FN_EDIT, FN_CENTER, 0);
        } else fn_row(c, X0, y, wl, &r);
    }
    if (m->n > LIST_N) fn_scroll(c, X0 + wl + G, LIST_Y, LIST_N * LIST_ROW, m->first, LIST_N, m->n, FN_BG);
}

/* ================================================================================================ page of rows, result chip, buttons */
static void buttons(fn_ctx *c, const char *const *btn, int n, int focus)
{
    int i, bw = n == 2 ? 114 : FW;
    for (i = 0; i < n; i++) fn_button(c, X0 + i * (bw + G), 104, bw, 28, btn[i], i == focus ? FN_ST_SEL : FN_ST_NORMAL, FN_BG, T17(c));
}

void lcr_page_screen(fn_ctx *c, void *page)
{
    const lcr_page *p = (const lcr_page *)page; int i, rows = p->nbtn ? 3 : 4, hr = p->nbtn ? 24 : LIST_ROW; fn_row_t r;
    title(c, p->title, p->right);
    if (p->chip) fn_chip(c, W - X0 - 76, 2, 76, 24, p->chip, (fn_chip_kind)p->chip_kind, T17(c));
    fn_tile(c, X0, LIST_Y, FW, rows * hr, FN_ZONE1);
    for (i = 0; i < rows && i < p->n; i++) {
        fn_row_init(&r, p->row[i].label); r.h = (uint8_t)hr; r.font = T17(c); r.value = p->row[i].value; r.vcol = FN_TEXT;
        fn_row(c, X0, LIST_Y + hr * i, FW, &r);
    }
    if (p->nbtn) buttons(c, p->btn, p->nbtn, p->focus);
}

/* ================================================================================================ a task with one instruction */
void lcr_task_screen(fn_ctx *c, void *task)
{
    const lcr_task *t = (const lcr_task *)task; const fn_font_t *f20 = T20(c), *f17 = T17(c);
    title(c, t->title, t->right);
    fn_tile(c, X0, LIST_Y, FW, 72, FN_ZONE1);
    fn_text(c, f20, X0 + 8, LIST_Y + 10, t->line1, FN_TEXT, FN_ZONE1, FN_LEFT);
    if (t->line2) fn_text(c, f17, X0 + 8, LIST_Y + 44, t->line2, FN_TEXT2, FN_ZONE1, FN_LEFT);
    if (t->prog) {                                                  /* measuring: what is being measured, how far */
        fn_tile(c, X0, 104, FW, 28, FN_ZONE1);
        fn_label(c, f17, X0 + 8, 104, 28, t->prog, FN_TEXT, FN_ZONE1, FN_LEFT, 0);
        fn_bar(c, X0 + 128, 104 + 10, FW - 136, t->percent, 100, FN_ZONE1, FN_ACCENT);
    } else if (t->now_label) {                                      /* what is between the tips now, and whether it is the right part */
        fn_numval n; fn_numfmt nf; char u[12]; int wv = t->chip ? FW - 80 : FW;
        fn_tile(c, X0, 104, wv, 28, FN_ZONE1);
        fn_text(c, f17, X0 + 8, fn_base(f17, f20, 104, 28), t->now_label, FN_TEXT2, FN_ZONE1, FN_LEFT);
        if (t->now_e10 == 127) { fn_fmt_dashes(&n, 4, 4); n.unit = t->now_base; }
        else { const char *pre = fn_fmt_eng(&n, t->now_mant, t->now_e10, 4, 0); n.unit = unit_str(u, pre, t->now_base); }
        fn_numfmt_init(&nf, f20, FN_TEXT, FN_ZONE1); nf.unit_w = (int16_t)fn_text_width(f20, "m" OHM);
        fn_num(c, &nf, X0 + wv - 6, fn_ty(f20, 104, 28), &n);
        if (t->chip) fn_chip(c, X0 + FW - 76, 104, 76, 28, t->chip, (fn_chip_kind)t->chip_kind, f17);
    }
}

/* ================================================================================================ calibration: result of one step */
void lcr_calres_screen(fn_ctx *c, void *res)
{
    static const char *const HDR[3] = {"100", "1 k", "10 k"};
    const lcr_calres *q = (const lcr_calres *)res; const fn_font_t *f = T17(c); int i, j; fn_numval n; fn_numfmt nf;
    title(c, q->title, q->right);
    fn_tile(c, X0, LIST_Y, FW, 72, FN_ZONE1);
    fn_label(c, f, X0 + 6, LIST_Y, 24, "Hz", FN_TEXT2, FN_ZONE1, FN_LEFT, 0);
    for (j = 0; j < 3; j++) fn_label(c, f, X0 + 46 + 60 * (j + 1), LIST_Y, 24, HDR[j], FN_TEXT2, FN_ZONE1, FN_RIGHT, 0);
    for (i = 0; i < 2; i++) {
        fn_label(c, f, X0 + 6, LIST_Y + 24 * (i + 1), 24, LEVEL[i], FN_TEXT2, FN_ZONE1, FN_LEFT, 0);
        for (j = 0; j < 3; j++) {
            fn_fmt_fixed(&n, q->dev[i][j], 1, 2, 1); n.unit = 0; fn_numfmt_init(&nf, f, FN_TEXT, FN_ZONE1); nf.sign = 2;
            fn_num(c, &nf, X0 + 46 + 60 * (j + 1), fn_ty(f, LIST_Y + 24 * (i + 1), 24), &n);
        }
    }
    buttons(c, q->btn, 2, q->focus);
}

/* ================================================================================================ error, question */
void lcr_err_screen(fn_ctx *c, void *err)
{
    const lcr_err *e = (const lcr_err *)err; const fn_font_t *f20 = T20(c), *f17 = T17(c);
    fn_tile(c, X0, X0, FW, H - 7, FN_ERROR);
    fn_text(c, f20, X0 + 8, X0 + 10, e->title, FN_ON_STATE, FN_ERROR, FN_LEFT);
    fn_para(c, f17, X0 + 8, X0 + 44, FW - 16, e->reason, FN_ON_STATE, FN_ERROR, 2, 24);
    if (e->action) fn_text(c, f17, X0 + FW - 8, H - 3 - 8 - 17, e->action, FN_ON_STATE, FN_ERROR, FN_RIGHT);
}

void lcr_ask_screen(fn_ctx *c, void *ask)
{
    const lcr_ask *a = (const lcr_ask *)ask; const fn_font_t *f20 = T20(c), *f17 = T17(c); int i;
    fn_tile(c, X0, X0, FW, H - 7, FN_ZONE2);
    fn_text(c, f20, X0 + 8, X0 + 10, a->ask, FN_TEXT, FN_ZONE2, FN_LEFT);
    if (a->more) fn_para(c, f17, X0 + 8, X0 + 42, FW - 16, a->more, FN_TEXT2, FN_ZONE2, 2, 24);
    for (i = 0; i < 2; i++) fn_button(c, X0 + 8 + i * 110, 96, 106, 28, a->btn[i], i == a->focus ? FN_ST_SEL : FN_ST_NORMAL, FN_ZONE2, f17);
}

/* ================================================================================================ legibility test card
   The same words in the three text faces and the three numeral faces, on the two fills used most. */
void lcr_testcard(fn_ctx *c, void *unused)
{
    int i; (void)unused;
    fn_tile(c, X0, X0, FW, 76, FN_ZONE1);
    for (i = 0; i < 3; i++) {
        const fn_font_t *f = c->cfg.font[FN_F_TEXT15 + i]; int y = X0 + 5 + 24 * i;
        fn_text(c, f, X0 + 6, y, "ESR 19.3 m" OHM, FN_TEXT, FN_ZONE1, FN_LEFT); fn_text(c, f, 140, y, "Cs 1 kHz", FN_TEXT2, FN_ZONE1, FN_LEFT);
    }
    fn_text(c, N37(c), X0, 86, "47.03", FN_TEXT, FN_BG, FN_LEFT);
    fn_text(c, N46(c), 112, 82, "98.74", FN_TEXT, FN_BG, FN_LEFT);
}
