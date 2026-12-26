/* The working screens: main screen, menu, calibration.  Drawn by design/src/lcr_ui.c; here is what they show and what the keys do. */
#ifndef WORK_H
#define WORK_H
#include <stdint.h>
#include "fn.h"
#include "../../design/src/lcr_ui.h"
void ui_init(void);
void ui_step(void);                                 /* keys, measuring, then the screen if something changed; never waits for a reading */
typedef void (*ui_send_fn)(void *u, int x, int y, int w, int h, const uint16_t *px);
void ui_shot(ui_send_fn f);                         /* the same picture once more, to f instead of the display */
void ui_draw_now(void);                             /* the whole screen again, blocking */
enum { PG_MAIN, PG_MENU, PG_ABOUT, PG_ASK_CAL, PG_CAL, PG_ASK_SAVE, PG_ERROR, PG_ZERO, PG_ZERO_ASK };
uint32_t ui_page(void);
/* for the checks: what is on the screen */
const lcr_task *ui_task(void);
const lcr_ask *ui_ask(void);
#endif
