/* LCR-ST1 user interface.  Every screen is one function of (context, view): it draws the whole screen with the
   FNIRSI style library and holds no state.  The firmware fills `lcr_view` from the measurement and the keys.
   Screen 240x135, class FN_CLASS_X. */
#ifndef LCR_UI_H
#define LCR_UI_H
#include "fn.h"

enum { LAY_A, LAY_B, LAY_C };                                       /* layouts of the main screen; the firmware uses LAY_A */
enum { M_AUTO, M_R, M_C, M_L, M_DIODE, M_CONT, M_N };
enum { V_NUM, V_NONE, V_OL, V_FIX };                                /* a value, nothing measured (dashes), overload, fixed point (e10 = digits after the point) */
/* state word in its fixed place; the highest in this order wins */
enum { W_NONE, W_HOLD, W_OPEN, W_PASS, W_FAIL, W_BEEP, W_F_UP, W_F_DOWN, W_V_UP, W_RANGE, W_LAST };       /* W_LAST: the part is gone, its value stays */
enum { B_OK, B_LOW, B_CHARGE, B_PC };                               /* the power place */
enum { S_NONE, S_ENG, S_FIX, S_TEXT };

typedef struct {                                                    /* one helper value under the main one */
    const char *label;
    uint8_t kind;                                                   /* S_* */
    int32_t mant; int8_t e10; uint8_t nd; const char *base;         /* S_ENG: mant * 10^e10, nd digits, base unit; mant < 0 with e10 = 127: dashes */
    int32_t counts; uint8_t ints, frac, sign; const char *unit;     /* S_FIX */
    const char *text;                                               /* S_TEXT */
} lcr_sec;

typedef struct {
    uint8_t layout, mode, fidx, fauto, lidx, lauto;
    const char *label;                                              /* Cs Cp Ls Lp Rs Rp Vf R, 0 = none */
    uint8_t kind; int32_t mant; int8_t e10; uint8_t nd, grey; const char *base;
    lcr_sec sec[2];
    uint8_t word, settled, power;
    uint8_t held; uint16_t held_frac256; const char *held_name;     /* a key is held: the long action is named, then done at 800 ms */
    uint8_t lowbox;                                                 /* seconds to power-off, 0 = no box */
    const char *note;                                               /* notice in the lowest row for 3 s, or 0 */
    uint8_t focus;                                                  /* 0 none; 1 mode, 2 frequency, 3 level: a selected field; the firmware uses 0 */
} lcr_view;

typedef struct { const char *label, *value; uint8_t nav, toggle; } lcr_item;
typedef struct { const char *title; const lcr_item *item; uint8_t n, first, focus, edit; const char *edit_value; } lcr_menu;

/* a page of plain rows with one or two buttons below (zero result, about, PC link, keys) */
typedef struct { const char *title, *right; const lcr_item *row; uint8_t n; const char *chip; uint8_t chip_kind; const char *btn[2]; uint8_t nbtn, focus; } lcr_page;

typedef struct {                                                    /* open / short zeroing and one calibration step */
    const char *title, *right, *line1, *line2;
    uint8_t percent; const char *prog;                              /* progress shown when prog != 0 */
    const char *now_label; int32_t now_mant; int8_t now_e10; const char *now_base; const char *chip; uint8_t chip_kind;
} lcr_task;

typedef struct { const char *title, *right; int16_t dev[2][3]; const char *btn[2]; uint8_t focus; } lcr_calres;   /* deviation in 0.01 % */
typedef struct { const char *title, *reason, *action; } lcr_err;
typedef struct { const char *ask, *more; const char *btn[2]; uint8_t focus; } lcr_ask;

void lcr_main(fn_ctx *c, void *view);
void lcr_menu_screen(fn_ctx *c, void *menu);
void lcr_page_screen(fn_ctx *c, void *page);
void lcr_task_screen(fn_ctx *c, void *task);
void lcr_calres_screen(fn_ctx *c, void *res);
void lcr_err_screen(fn_ctx *c, void *err);
void lcr_ask_screen(fn_ctx *c, void *ask);
void lcr_testcard(fn_ctx *c, void *unused);                         /* legibility test card */

#endif
