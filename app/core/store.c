#include "store.h"
#include "hal.h"
#include <string.h>

#define MAGIC 0x3154534Cu                           /* "LST1" */
#define VERSION 4u                                  /* 1: the calibration alone; 2: and 8 bytes of settings; 3: 12 bytes; 4: 16 bytes */
typedef struct { uint32_t magic, version, len, seq; cal_t cal; settings_t set; uint32_t crc; } rec_t;       /* crc: everything before it */
typedef union { rec_t r; uint32_t w[STORE_PAGE / 4]; } page_t;
_Static_assert(sizeof(rec_t) <= STORE_PAGE && sizeof(cal_t) == 3 * 21 * 8 + 4 && sizeof(settings_t) == 16, "layout of the record: raise VERSION when it changes");
static const uint8_t set_bytes[VERSION + 1] = { 0, 0, 8, 12, sizeof(settings_t) };      /* by version; the crc follows right after */

static uint32_t crc32(const uint32_t *w, uint32_t n)
{
    uint32_t c = ~0u;
    while (n--) { c ^= *w++; for (int k = 0; k < 32; k++) c = c >> 1 ^ (0xEDB88320u & -(c & 1)); }
    return ~c;
}

static bool sane(const cal_t *c)
{
    const float *f = (const float *)c;
    for (uint32_t i = 0; i < sizeof c->f / 4; i++) if (!(fabsf(f[i]) < 1e6f)) return false;     /* also refuses NaN */
    for (uint32_t q = 0; q < F_N; q++) if (fabsf(c->f[q].k[0].re - 100) > 6 || fabsf(c->f[q].k[1].re - 10000) > 600) return false;
    return c->level <= 1;
}

static const rec_t *valid(uint32_t copy, settings_t *set)
{
    const page_t *p = (const page_t *)hal_store_page(copy);
    if (p->r.magic != MAGIC || !p->r.seq || p->r.seq == ~0u) return 0;
    if (p->r.version < 1 || p->r.version > VERSION || p->r.len != sizeof(rec_t) - sizeof(settings_t) + set_bytes[p->r.version]) return 0;
    uint32_t n = p->r.len / 4 - 1;
    if (crc32(p->w, n) != p->w[n] || !sane(&p->r.cal)) return 0;
    if (set) {                                      /* fields that the record does not have keep their values */
        settings_t t = *set;
        memcpy(&t, &p->r.set, set_bytes[p->r.version]);
        if (!settings_ok(&t)) return 0;
        *set = t;
    }
    return &p->r;
}
static const rec_t *newest(uint32_t *copy)
{
    const rec_t *a = valid(0, 0), *b = valid(1, 0);
    bool second = b && (!a || b->seq > a->seq);
    if (copy) *copy = second;
    return second ? b : a;
}

uint32_t store_seq(void) { const rec_t *r = newest(0); return r ? r->seq : 0; }

uint32_t store_load(cal_t *cal, settings_t *set)
{
    uint32_t at;
    const rec_t *r = newest(&at);
    if (r) { *cal = r->cal; valid(at, set); return STORE_OK; }       /* impossible settings: the present ones stay, the calibration counts */
    for (uint32_t c = 0; c < 2; c++) for (uint32_t i = 0; i < STORE_PAGE / 4; i++) if (hal_store_page(c)[i] != ~0u) return STORE_BAD;
    return STORE_EMPTY;
}

uint32_t store_save(const cal_t *cal, const settings_t *set)
{
    static page_t p;
    uint32_t at;
    const rec_t *old = newest(&at);
    if (!sane(cal) || !settings_ok(set)) return STORE_BAD;
    if (hal_battery_mv() < 3400) return STORE_LOW_BATTERY;
    memset(&p, 0xFF, sizeof p);
    p.r.magic = MAGIC; p.r.version = VERSION; p.r.len = sizeof(rec_t); p.r.seq = old ? old->seq + 1 : 1;
    p.r.cal = *cal; p.r.set = *set;
    p.r.crc = crc32(p.w, (sizeof(rec_t) - 4) / 4);
    at = old ? !at : 0;
    if (!hal_store_write(at, p.w)) return STORE_WRITE_FAILED;
    return valid(at, 0) && !memcmp(hal_store_page(at), p.w, sizeof p) ? STORE_OK : STORE_WRITE_FAILED;
}
