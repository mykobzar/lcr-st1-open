#include "app.h"
#include "cmd.h"
#include "inst.h"
#include "clock.h"
#include "work.h"

void app_init(void)
{
    sig_pga((sig_step_t){ 1, 0 });
    sig_start(F_1K, 1000, 1);                       /* about half of the full level, 10 kohm source */
    inst_init();
    clock_init();
    ui_init();
}

void app_step(void)
{
    char line[121];
    if (hal_usb_line(line, sizeof line) > 0) cmd_line(line);
    cmd_poll();
    ui_step();
    static bool waiting;                            /* writing stops everything for up to 0.6 s: not under a calibration, a menu or the PC's work */
    bool idle = !cmd_remote() && ui_page() == PG_MAIN;
    if (clock_step(idle)) waiting = true;
    if (waiting && idle) { waiting = false; clock_store(); }
}
