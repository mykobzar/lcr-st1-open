#include "inst.h"
#include "store.h"
#include "calrun.h"

cal_t cal_now;
settings_t set_now;

bool settings_ok(const settings_t *s)
{
    return s->level <= 1 && s->model < MODEL_N && (s->beep_ohm == 10 || s->beep_ohm == 30 || s->beep_ohm == 100) && s->sound <= 1
        && s->off_min <= 60 && s->light <= 1 && s->bright >= 10 && s->bright <= 100 && s->r180 <= 1
        && s->tol >= 1 && s->tol <= 20 && s->ref <= 1 && s->wheel <= 1 && s->verdict <= VERDICT_FAIL && s->clk <= 3000 && s->clk >= -3000 && s->no_keep <= 1;
}

uint32_t inst_init(void)
{
    cal_nominal(&cal_now);
    set_now = (settings_t){ .level = 1, .beep_ohm = 30, .sound = 1, .off_min = 10, .bright = 100, .tol = 5, .verdict = VERDICT_FAIL };      /* 100 %: without PWM, the largest noise source */
    calrun_begin();
    return store_load(&cal_now, &set_now);
}
