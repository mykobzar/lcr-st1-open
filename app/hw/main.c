/* LCR-ST1.  Flash is written only by hw/flash.c, on the two pages of the stored record. */
#include "board.h"
#include "lcd.h"
#include "sig_hw.h"
#include "usb.h"
#include "app.h"

int main(void)
{
    board_init();
    lcd_init();
    sig_hw_init();
    app_init();
    lcd_on();
    usb_init();
    for (;;) {
        hal_wdt_feed();
        usb_poll();
        app_step();
    }
}
