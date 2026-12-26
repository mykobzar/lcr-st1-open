#include "keys.h"
#include <string.h>
#define STEADY 12                                   /* ms */

void keys_init(keys_t *k, uint32_t raw)
{
    memset(k, 0, sizeof *k);
    k->down = k->muted = (uint8_t)raw;
}

static void put(keys_t *k, uint32_t e)
{
    uint8_t n = (uint8_t)((k->head + 1) & 7);
    if (n != k->tail) { k->q[k->head] = (uint16_t)e; k->head = n; }
}

bool keys_tick(keys_t *k, uint32_t raw)
{
    k->force = raw & KEY_POWER ? (uint16_t)(k->force + (k->force < KEY_FORCE_MS)) : 0;
    for (uint32_t i = 0; i < KEY_N; i++) {
        uint8_t b = (uint8_t)(1u << i);
        if (!(raw & b) == !(k->down & b)) k->count[i] = 0;
        else if (++k->count[i] >= STEADY) {
            k->count[i] = 0;
            k->down ^= b;
            if (!(k->down & b)) {
                if (!(k->muted & b) && k->held[i] < KEY_LONG_MS) put(k, b);
                k->muted &= (uint8_t)~b;
            }
            k->held[i] = 0;
        }
        if (k->down & b && k->held[i] < KEY_LONG_MS && ++k->held[i] == KEY_LONG_MS && !(k->muted & b)) put(k, b | KEY_LONG);
    }
    return k->force >= KEY_FORCE_MS;
}

uint32_t keys_event(keys_t *k)
{
    if (k->head == k->tail) return 0;
    uint32_t e = k->q[k->tail];
    k->tail = (uint8_t)((k->tail + 1) & 7);
    return e;
}
