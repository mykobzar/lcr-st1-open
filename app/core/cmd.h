/* Text commands, one per line. Every command answers one line "OK ..." or "ERR ..."; docs/pc/serial.md. */
#ifndef CMD_H
#define CMD_H
#include <stdint.h>
#include "sig.h"
enum { LCD_QUIET, LCD_NORMAL, LCD_LOAD };           /* no drawing; normal; full frames without a pause (noise test) */
typedef struct { uint8_t lcd, dirty; uint16_t key; } ui_state_t;   /* key: pressed by a command */
extern ui_state_t ui_state;

void cmd_line(char *line);
bool cmd_remote(void);                              /* the PC measures */
void cmd_release(void);                             /* the screens measure again */
void cmd_poll(void);                                /* sends finished blocks and captures */
void out_path(char *t, sig_step_t s);               /* "V3" */
#endif
