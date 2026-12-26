/* Debounce and long press. keys_tick runs every millisecond. */
#ifndef KEYS_H
#define KEYS_H
#include <stdint.h>
#include <stdbool.h>
enum { KEY_POWER = 1, KEY_M = 2, KEY_IN = 4, KEY_PRESS = 8, KEY_OUT = 16, KEY_N = 5 };
#define KEY_LONG 0x100                              /* event: KEY_x = short press, on release; KEY_x | KEY_LONG at 800 ms */
#define KEY_LONG_MS 800
#define KEY_FORCE_MS 6000
typedef struct { uint8_t count[KEY_N], down, muted; uint16_t held[KEY_N], force; uint16_t q[8]; uint8_t head, tail; } keys_t;
void keys_init(keys_t *k, uint32_t raw);            /* a key that is down now is ignored until it is released */
bool keys_tick(keys_t *k, uint32_t raw);            /* true: the power key was down for KEY_FORCE_MS */
uint32_t keys_event(keys_t *k);
#endif
