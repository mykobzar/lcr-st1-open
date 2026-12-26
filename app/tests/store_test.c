/* The record in two copies: power cut after every single word of a save, damaged bits, wear order. */
#include "store.h"
#include "hal.h"
#include <stdio.h>
#include <string.h>
static int checks, fails;
#define CHECK(x, ...) do { checks++; if (!(x)) { fails++; if (fails < 20) { printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); puts(""); } } } while (0)
bool settings_ok(const settings_t *s) { return s->beep_ohm == 30 && s->level <= 1 && s->tol; }
static uint32_t page[2][512], mv = 4000, writes[2]; static int cut = -1;     /* cut: the supply fails after that many words */
const uint32_t *hal_store_page(uint32_t c) { return page[c]; }
uint32_t hal_battery_mv(void) { return mv; }
bool hal_store_write(uint32_t c, const uint32_t *w)
{
    writes[c]++;
    if (cut == 0) { memset(page[c], 0xA5, 1000); return false; }              /* in the middle of the erase */
    memset(page[c], 0xFF, 2048);
    for (int i = 0; i < 512; i++) { if (cut > 0 && i == cut - 1) return false; page[c][i] = w[i]; }
    return true;
}
int main(void)
{
    cal_t a, b; settings_t set = { .level = 1, .beep_ohm = 30, .off_min = 10, .bright = 100, .tol = 5 }, sb = set; memset(page, 0xFF, sizeof page); cal_nominal(&a); a.level = 1; b = a;
    CHECK(store_load(&b, &sb) == STORE_EMPTY && !store_seq(), "empty");
    for (uint32_t n = 1; n < 8; n++) { a.f[0].k[0].re = 100 + (float)n / 100; CHECK(store_save(&a, &set) == STORE_OK && store_seq() == n, "save %u", n); memset(&b, 0, sizeof b); CHECK(store_load(&b, &sb) == STORE_OK && !memcmp(&a, &b, sizeof a), "load %u", n); }
    CHECK(writes[0] == 4 && writes[1] == 3, "copies in turns");
    uint32_t keep[2][512]; memcpy(keep, page, sizeof page); cal_t c = a; c.f[1].zs.re = 0.02f;
    for (int q = 0; q <= 513; q++) {                                          /* the old record or the new one, never nothing */
        memcpy(page, keep, sizeof page); cut = q; uint32_t r = store_save(&c, &set); cut = -1;
        CHECK(store_load(&b, &sb) == STORE_OK && (!memcmp(&b, &a, sizeof b) || !memcmp(&b, &c, sizeof b)), "cut %d", q);
        CHECK(r != STORE_OK || !memcmp(&b, &c, sizeof b), "cut %d reported as saved", q);
        CHECK(store_save(&c, &set) == STORE_OK && store_load(&b, &sb) == STORE_OK && !memcmp(&b, &c, sizeof b), "save after cut %d", q);
    }
    memcpy(page, keep, sizeof page); uint32_t used = (sizeof(cal_t) + sizeof(settings_t) + 20) / 4, top = store_seq();
    for (uint32_t i = 0; i < used * 32; i++) { page[0][i / 32] ^= 1u << i % 32; CHECK(store_load(&b, &sb) == STORE_OK && store_seq() == top - 1, "bit %u", i); page[0][i / 32] ^= 1u << i % 32; }
    page[0][9] ^= 1; page[1][9] ^= 1; b = c; CHECK(store_load(&b, &sb) == STORE_BAD && !memcmp(&b, &c, sizeof b), "both damaged");
    /* the record of version 1: calibration only, settings stay as they are */
    { static uint32_t v1[512]; memcpy(v1, keep[0], 2048); uint32_t n = 4 + sizeof(cal_t) / 4, crc = ~0u; v1[1] = 1; v1[2] = 4 * (n + 1); for (uint32_t i = 0; i < n; i++) { crc ^= v1[i]; for (int k = 0; k < 32; k++) crc = crc >> 1 ^ (0xEDB88320u & -(crc & 1)); } v1[n] = ~crc; for (uint32_t i = n + 1; i < 512; i++) v1[i] = ~0u;
      memset(page, 0xFF, sizeof page); memcpy(page[0], v1, 2048); sb = set; sb.model = 2; CHECK(store_load(&b, &sb) == STORE_OK && sb.model == 2 && !memcmp(&b, &a, sizeof a), "record of version 1"); CHECK(store_save(&b, &set) == STORE_OK && !memcmp(page[0], v1, 2048), "version 1 record kept as the older copy"); CHECK(store_load(&b, &sb) == STORE_OK && !sb.model, "new record"); }
    /* the record of version 2: the first 8 bytes of the settings, the new fields keep their defaults */
    { static uint32_t v2[512]; memcpy(v2, keep[0], 2048); uint32_t n = 4 + sizeof(cal_t) / 4 + 2, crc = ~0u; v2[1] = 2; v2[2] = 4 * (n + 1); v2[n - 2] = 0x0A011E00u | 0; for (uint32_t i = 0; i < n; i++) { crc ^= v2[i]; for (int k = 0; k < 32; k++) crc = crc >> 1 ^ (0xEDB88320u & -(crc & 1)); } v2[n] = ~crc; for (uint32_t i = n + 1; i < 512; i++) v2[i] = ~0u;
      ((uint8_t *)&v2[n - 2])[0] = 0; ((uint8_t *)&v2[n - 2])[1] = 1; ((uint8_t *)&v2[n - 2])[2] = 30; crc = ~0u; for (uint32_t i = 0; i < n; i++) { crc ^= v2[i]; for (int k = 0; k < 32; k++) crc = crc >> 1 ^ (0xEDB88320u & -(crc & 1)); } v2[n] = ~crc;
      memset(page, 0xFF, sizeof page); memcpy(page[1], v2, 2048); sb = set; sb.tol = 10; CHECK(store_load(&b, &sb) == STORE_OK && sb.model == 1 && !sb.level && sb.tol == 10 && !memcmp(&b, &a, sizeof a), "record of version 2"); CHECK(store_save(&b, &sb) == STORE_OK && !memcmp(page[1], v2, 2048) && store_load(&b, &sb) == STORE_OK && sb.tol == 10, "saved as version 3"); }
    set.beep_ohm = 31; memcpy(page, keep, sizeof page); CHECK(store_save(&a, &set) == STORE_BAD && !memcmp(page, keep, sizeof page), "bad settings"); set.beep_ohm = 30;
    memcpy(page, keep, sizeof page); mv = 3300; CHECK(store_save(&a, &set) == STORE_LOW_BATTERY && !memcmp(page, keep, sizeof page), "low battery"); mv = 4000;
    a.f[2].k[1].re = NAN; CHECK(store_save(&a, &set) == STORE_BAD && !memcmp(page, keep, sizeof page), "NaN"); a.f[2].k[1].re = 12000; CHECK(store_save(&a, &set) == STORE_BAD, "scale");
    printf("store: %d checks, %d failed\n", checks, fails); return fails != 0;
}
