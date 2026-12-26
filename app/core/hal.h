/* Everything the portable code asks from the hardware. hw/ implements it for the instrument, the checks in tests/ for the PC. */
#ifndef HAL_H
#define HAL_H
#include <stdint.h>
#include <stdbool.h>

/* board */
uint32_t hal_ms(void);
void hal_wdt_feed(void);
void hal_off(void);                                 /* does not return on the instrument */
uint32_t hal_keys_raw(void);                        /* KEY_* mask, not debounced */
uint32_t hal_key_event(void);                       /* next debounced event, 0 = none (keys.h) */
void hal_backlight(uint32_t percent);
void hal_beep(uint32_t ms);                         /* 4 kHz for that time from now; 0 = silent */
uint32_t hal_battery_mv(void);
uint32_t hal_reset_cause(void);                     /* CRM_CTRLSTS bits 24..31 at start */

/* display: RGB565, blocking until the pixels are out */
void hal_lcd_write(int x, int y, int w, int h, const uint16_t *px);
void hal_lcd_rotate(bool r180);

/* generator and sampler: started together by hardware, the phase relation is fixed until the next start */
#define SIG_BUF 3840                                /* samples in the circular buffer: whole periods at every frequency */
#define SIG_HALF (SIG_BUF / 2)
#define SIG_DAC_MAX 960
void hal_sig_start(uint32_t adc_ticks, uint32_t dac_ticks, const uint16_t *dac, uint32_t ndac);   /* 48 MHz ticks per sample */
void hal_sig_adc(uint32_t spt, uint32_t div);      /* from the next start: longest sample time code 0..7, clock 48 MHz / 2 (div + 1), div 0..1 */
void hal_sig_pga(uint32_t ch, uint32_t gain);       /* ch 0 = I, 1 = V; gain 0..7 = 1..128; allowed in the interrupt */
void hal_sig_range(uint32_t range);                 /* 0 = 100 ohm, 1 = 10 kohm */
uint32_t hal_sig_pos(void);                         /* index of the sample written next */
void sig_half(const uint16_t *half, uint32_t which, bool lost);     /* called by hw in the interrupt: half `which` is complete */
uint32_t hal_lock(void);
void hal_unlock(uint32_t m);

/* the stored record: copy 0 or 1, 512 words; the hardware layer knows no other place */
const uint32_t *hal_store_page(uint32_t copy);
bool hal_store_write(uint32_t copy, const uint32_t *words);     /* erases, writes, reads back; interrupts off for up to 0.6 s */

/* USB serial port */
bool hal_usb_mounted(void);
bool hal_usb_open(void);
int hal_usb_line(char *buf, int cap);               /* length of one received line, -1 = none */
bool hal_usb_write(const char *s, uint32_t n);      /* waits up to 200 ms; false: the PC did not take all of it */
uint32_t hal_usb_room(void);
void hal_usb_trim(bool on);                         /* clock trimmed by the USB frames (ACC) */
uint32_t hal_usb_trim_state(void);                  /* ACC_CTRL2 */
uint32_t hal_usb_frame(void);                       /* number of the last frame, 11 bits */
bool hal_usb_edge(uint32_t *ticks, uint32_t *frame);        /* waits for the next frame, up to 2 ms; false: none came */
uint32_t hal_clock_ticks(uint32_t frames);          /* 48 MHz ticks in that many 1 ms USB frames; 0 = no frames */
#endif
