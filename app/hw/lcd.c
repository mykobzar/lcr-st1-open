/* ST7789, 240 x 135, SPI3 at 24 MHz, one data line. Register values and delays for this panel. */
#include "at32f403a.h"
#include "board.h"
#include "lcd.h"

#define CS(v) ((v) ? (GPIO_SCR(GPIOA) = BIT(15)) : (GPIO_CLR(GPIOA) = BIT(15)))
#define DC(v) ((v) ? (GPIO_SCR(GPIOB) = BIT(2)) : (GPIO_CLR(GPIOB) = BIT(2)))
#define CTRL8  0xC344u                              /* master, mode 0, /2, software CS, transmit only on one line, on */
#define CTRL16 0xCB44u
static uint8_t row0 = 52;

static void spi_idle(void) { while (!(SPI3_STS & BIT(1))) { } while (SPI3_STS & BIT(7)) { } }
static void frame16(int on) { spi_idle(); SPI3_CTRL1 = (on ? CTRL16 : CTRL8) & ~BIT(6); SPI3_CTRL1 = on ? CTRL16 : CTRL8; }
static void put8(uint32_t v) { while (!(SPI3_STS & BIT(1))) { } SPI3_DT = v; }

static void cmd(uint8_t c, const uint8_t *d, int n)
{
    CS(0); DC(0); put8(c); spi_idle(); DC(1);
    for (int i = 0; i < n; i++) put8(d[i]);
    spi_idle(); CS(1);
}

void hal_lcd_rotate(bool r180)
{
    cmd(0x36, (const uint8_t[]){r180 ? 0x60 : 0xA0}, 1);
    row0 = r180 ? 53 : 52;
}

void lcd_init(void)
{
    static const uint8_t seq[] = {                  /* command, count, data */
        0x3A, 1, 0x05, 0xB2, 5, 0x0C, 0x0C, 0x00, 0x33, 0x33, 0xC0, 1, 0x2C, 0xC2, 1, 0x01, 0xB7, 1, 0x35, 0xBB, 1, 0x19,
        0xC3, 1, 0x12, 0xC4, 1, 0x20, 0xC6, 1, 0x0F, 0xD0, 2, 0xA4, 0xA1, 0x21, 0 };
    CRM_APB1EN |= BIT(15);
    GPIO_SCR(GPIOA) = BIT(15); GPIO_SCR(GPIOB) = BIT(1) | BIT(2);
    GPIO_CFGHR(GPIOA) = (GPIO_CFGHR(GPIOA) & ~(0xFu << 28)) | 0x1u << 28;                    /* PA15 CS */
    GPIO_CFGLR(GPIOB) = (GPIO_CFGLR(GPIOB) & ~0x00F0FFF0u) | 0x00909110u;                    /* PB1 reset, PB2 D/C, PB3 SCK, PB5 MOSI */
    SPI3_CTRL2 = BIT(1);                                                                     /* DMA for transmit */
    SPI3_CTRL1 = CTRL8 & ~BIT(6); SPI3_CTRL1 = CTRL8;
    GPIO_CLR(GPIOB) = BIT(1); delay_us(1000);
    GPIO_SCR(GPIOB) = BIT(1); delay_us(10000);
    cmd(0x11, 0, 0);
    delay_us(120000);
    hal_lcd_rotate(false);
    for (const uint8_t *p = seq; p < seq + sizeof seq; p += 2 + p[1]) cmd(p[0], p + 2, p[1]);
}

void hal_lcd_write(int x, int y, int w, int h, const uint16_t *px)
{
    int x0 = x + 40, x1 = x0 + w - 1, y0 = y + row0, y1 = y0 + h - 1;
    cmd(0x2A, (const uint8_t[]){(uint8_t)(x0 >> 8), (uint8_t)x0, (uint8_t)(x1 >> 8), (uint8_t)x1}, 4);
    cmd(0x2B, (const uint8_t[]){(uint8_t)(y0 >> 8), (uint8_t)y0, (uint8_t)(y1 >> 8), (uint8_t)y1}, 4);
    cmd(0x2C, 0, 0);
    CS(0);
    frame16(1);
    DMA_CTRL(DMA2, 2) = 0;
    DMA_CLR(DMA2) = 0xFu << 4;
    DMA_DTCNT(DMA2, 2) = (uint32_t)(w * h);
    DMA_PADDR(DMA2, 2) = 0x40003C0Cu;
    DMA_MADDR(DMA2, 2) = (uint32_t)px;
    DMA_CTRL(DMA2, 2) = 0x591;                      /* memory to SPI, 16 bit, low priority: the sampler goes first */
    while (!(DMA_STS(DMA2) & BIT(5))) { }
    DMA_CTRL(DMA2, 2) = 0;
    frame16(0);
    CS(1);
}
void lcd_on(void) { cmd(0x29, 0, 0); }
