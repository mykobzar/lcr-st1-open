/* A reading -> what the main screen shows.  No hardware, no keys. */
#ifndef SHOW_H
#define SHOW_H
#include "fn.h"
#include "../../design/src/lcr_ui.h"
#include "meas.h"
#include "probe.h"
typedef struct { fn_calm calm; int8_t dec, low; bool on; } calm_t;          /* counts of 10^dec; low = finest step shown */
typedef struct { calm_t main; uint8_t quantity, parallel, same; int32_t last; bool open; float value; } show_t;     /* value: of the shown quantity, 0 = none */
enum { QU_NONE, QU_R, QU_C, QU_L };
void show_reset(show_t *s);
/* fills the value, the helpers and the state word; returns true if the digits may be drawn again now */
bool show_meas(show_t *s, lcr_view *v, const meas_t *m, uint32_t mode, uint32_t model, uint32_t ms);
void show_diode(lcr_view *v, const diode_t *d);
bool show_cont(show_t *s, lcr_view *v, bool on, float ohm, uint32_t limit, uint32_t ms);
typedef struct { uint8_t q; float ref; } cmp_t;     /* q = QU_NONE: compare is off */
uint32_t show_compare(const show_t *s, lcr_view *v, const cmp_t *c, uint32_t tol);     /* replaces the helpers; returns W_NONE, W_PASS or W_FAIL */
bool show_is_open(const meas_t *m);
uint32_t show_best_freq(const meas_t *m);           /* the frequency that suits the part */
#endif
