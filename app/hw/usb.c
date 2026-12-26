/* Virtual COM port on TinyUSB. The stack runs from the main loop (usb_poll); the interrupt only collects events. */
#include "at32f403a.h"
#include "board.h"
#include "usb.h"
#include "version.h"
#include "tusb.h"
#include <string.h>

void USB_Handler(void);
void USB_Handler(void) { tud_int_handler(0); }
uint32_t tusb_time_millis_api(void) { return hal_ms(); }

void hal_usb_trim(bool on)                          /* ACC: HICK follows the start-of-frame of the PC, 7990/8000/8010 */
{
    ACC_CTRL1 = 0;
    ACC_C1 = 7990; ACC_C2 = 8000; ACC_C3 = 8010;
    if (on) ACC_CTRL1 = 0x103;                      /* step 1, trim field, on */
}
uint32_t hal_usb_trim_state(void) { return ACC_CTRL2; }

void usb_init(void)
{
    CRM_MISC2 |= BIT(8);                            /* HICK 48 MHz to USB */
    CRM_APB1EN |= BIT(23);
    CRM_APB2EN |= BIT(22);                          /* ACC */
    for (uint32_t n = IRQ_USB_H; n <= IRQ_USB_L; n++) NVIC_IPR(n) = 0x20;
    NVIC_IPR(IRQ_USB_WAKE) = 0x20;
    const tusb_rhport_init_t init = { .role = TUSB_ROLE_DEVICE, .speed = TUSB_SPEED_FULL };
    tusb_init(0, &init);
    hal_usb_trim(true);
}

bool hal_usb_mounted(void) { return tud_ready(); }  /* not tud_mounted(): without a sense line a pulled cable only looks like a suspended bus */
bool hal_usb_open(void) { return tud_cdc_connected(); }
uint32_t hal_usb_room(void) { return tud_cdc_connected() ? tud_cdc_write_available() : 0; }
void usb_poll(void) { tud_task(); }

int hal_usb_line(char *buf, int cap)
{
    static char line[120];
    static int n;
    static bool skip;
    for (int c; tud_cdc_available() && (c = (int)tud_cdc_read_char()) >= 0; ) {
        if (c != '\n' && c != '\r') {
            if (n < (int)sizeof line) line[n++] = (char)c; else skip = true;    /* a line that is too long is discarded */
            continue;
        }
        int len = skip || n >= cap ? 0 : n;
        n = 0; skip = false;
        if (len) { memcpy(buf, line, (size_t)len); buf[len] = 0; return len; }
    }
    return -1;
}

bool hal_usb_write(const char *s, uint32_t n)
{
    if (!tud_cdc_connected()) { tud_cdc_write_clear(); return false; }
    for (uint32_t t = hal_ms(); n && hal_ms() - t < 200; tud_task()) {
        uint32_t k = tud_cdc_write(s, n);
        s += k; n -= k;
        tud_cdc_write_flush();
    }
    return !n;
}

uint32_t hal_usb_frame(void) { return USB_SOFRNUM & 0x7FF; }
bool hal_usb_edge(uint32_t *ticks, uint32_t *frame)
{
    uint32_t a = DWT_CYCCNT, f = USB_SOFRNUM & 0x7FF, g;
    while ((g = USB_SOFRNUM & 0x7FF) == f) if (DWT_CYCCNT - a > 96000u) return false;
    *ticks = DWT_CYCCNT; *frame = g;
    return true;
}
uint32_t hal_clock_ticks(uint32_t frames)
{
    uint32_t t0 = DWT_CYCCNT, a, b, f;
    #define WAIT_FRAME(var) for (f = USB_SOFRNUM & 0x7FF; (USB_SOFRNUM & 0x7FF) == f; ) if (DWT_CYCCNT - t0 > 480000u) return 0; \
        var = DWT_CYCCNT; f = USB_SOFRNUM & 0x7FF
    WAIT_FRAME(a);
    uint32_t start = f;
    while (((USB_SOFRNUM - start) & 0x7FF) < frames) {
        hal_wdt_feed();
        if (DWT_CYCCNT - a > (frames + 10) * 48500u) return 0;
    }
    b = DWT_CYCCNT;
    return b - a;
}

/* ---- descriptors: 2E3C:5740 is Artery's virtual COM port, so the PC tells this firmware by its product name. */
static const tusb_desc_device_t dev_desc = {
    .bLength = sizeof dev_desc, .bDescriptorType = TUSB_DESC_DEVICE, .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC, .bDeviceSubClass = MISC_SUBCLASS_COMMON, .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = 64, .idVendor = 0x2E3C, .idProduct = 0x5740, .bcdDevice = 0x0001,
    .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 0, .bNumConfigurations = 1,
};
static const uint8_t cfg_desc[] = {
    TUD_CONFIG_DESCRIPTOR(1, 2, 0, TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN, 0, 100),
    TUD_CDC_DESCRIPTOR(0, 2, 0x81, 8, 0x02, 0x82, 64),
};
const uint8_t *tud_descriptor_device_cb(void) { return (const uint8_t *)&dev_desc; }
const uint8_t *tud_descriptor_configuration_cb(uint8_t i) { (void)i; return cfg_desc; }
const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t lang)
{
    static uint16_t d[32];
    static const char *const s[] = { 0, "open firmware", FW_PRODUCT };
    uint32_t n = 0;
    (void)lang;
    if (index == 0) d[1 + n++] = 0x0409;
    else if (index < 3) for (const char *p = s[index]; *p && n < 31; p++) d[1 + n++] = (uint8_t)*p;
    else return 0;
    d[0] = (uint16_t)(TUSB_DESC_STRING << 8 | (2 * n + 2));
    return d;
}
