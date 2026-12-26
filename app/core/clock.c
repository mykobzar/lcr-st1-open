#include "clock.h"
#include "hal.h"
#include "store.h"
#include <math.h>
#define CLOCK_HZ 48000.0f                           /* ticks of a nominal clock in a frame */
#define WORTH 50                                    /* 1e-5: 0.05 % is worth a write */
enum { NO_FRAMES, SETTLE, FREE_WAIT, FREE, TRIM_WAIT, TRIMMED };
static uint8_t state;
static bool learned;
static float ratio;
static uint32_t frame, seen, since, t0, f0;

static float free_ratio(void) { return 1 + (float)set_now.clk * 1e-5f; }
float clock_ratio(void) { return ratio; }
static void go(uint8_t s) { state = s; since = hal_ms(); }
void clock_init(void) { state = NO_FRAMES; learned = false; ratio = free_ratio(); frame = hal_usb_frame(); seen = hal_ms() - 1000; }

/* 0: not yet; the frames are counted modulo 2048, so a window that got too long is thrown away */
static float window(void)
{
    uint32_t t1, f1, ms = hal_ms() - since;
    if (ms < 1000) return 0;
    float r = 0;
    if (ms < 1900 && hal_usb_edge(&t1, &f1)) r = (float)(t1 - t0) / ((float)((f1 - f0) & 0x7FF) * CLOCK_HZ);
    since = hal_ms();
    if (!hal_usb_edge(&t0, &f0)) since = hal_ms() - 1900;
    return fabsf(r - 1) < 0.03f ? r : 0;
}
static void open_window(uint8_t s) { go(s); if (!hal_usb_edge(&t0, &f0)) since = hal_ms() - 1900; }

bool clock_step(bool idle)
{
    uint32_t now = hal_ms(), f = hal_usb_frame();
    float r;
    if (f != frame) { frame = f; seen = now; }
    else if (now - seen > 50) {                     /* no PC: back to the known state */
        if (state != NO_FRAMES) { hal_usb_trim(false); go(NO_FRAMES); }
        ratio = free_ratio();
        return false;
    }
    switch (state) {
    case NO_FRAMES: hal_usb_trim(true); go(SETTLE); break;
    case SETTLE:                                    /* the PC sets the port up first */
        if (now - since < 3000) break;
        if (learned) open_window(TRIMMED);
        else if (idle) { hal_usb_trim(false); go(FREE_WAIT); }
        break;
    case FREE_WAIT: if (now - since >= 100) open_window(FREE); break;
    case FREE:
        if (!(r = window()) && now - since < 1900) break;
        hal_usb_trim(true); go(TRIM_WAIT);
        if (r > 0) {
            int32_t n = (int32_t)lrintf((r - 1) * 1e5f), d = n - set_now.clk;
            learned = true;
            if (d >= WORTH || d <= -WORTH) { set_now.clk = (int16_t)n; return true; }
        }
        break;
    case TRIM_WAIT: if (now - since >= 1000) open_window(TRIMMED); break;
    default: if ((r = window()) > 0) ratio = r; break;
    }
    return false;
}

void clock_store(void)
{
    static cal_t c;
    settings_t s = set_now;
    s.clk = 0;                                      /* stays if the record is older than this field */
    if (store_load(&c, &s) != STORE_OK || s.clk == set_now.clk) return;
    s.clk = set_now.clk;
    store_save(&c, &s);
}
