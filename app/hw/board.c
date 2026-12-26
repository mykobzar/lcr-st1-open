/* Clock, watchdog, keys, power latch, backlight, battery. Pins:
 * docs/hardware/lcr-st1.md. */
#include "board.h"
#include "at32f403a.h"
#include "keys.h"

static volatile uint32_t ms, beep;
static keys_t keys;

uint32_t hal_ms(void) { return ms; }
void hal_wdt_feed(void) { WDT_CMD = 0xAAAA; }
void delay_us(uint32_t us) { uint32_t t = DWT_CYCCNT; while (DWT_CYCCNT - t < us * 48u) { } }

uint32_t hal_keys_raw(void)
{
    uint32_t b = GPIO_IDT(GPIOB), k = 0;
    if (!(GPIO_IDT(GPIOD) & BIT(0))) k |= KEY_POWER;
    if (b & BIT(7)) k |= KEY_M;
    if (!(b & BIT(13))) k |= KEY_IN;                /* wheel towards the probes */
    if (!(b & BIT(14))) k |= KEY_PRESS;
    if (!(b & BIT(15))) k |= KEY_OUT;
    return k;
}

/* Off. The supply falls when the user lets the power key go. If a USB cable keeps it alive, the next press restarts. */
void hal_off(void)
{
    (void)irq_save();
    hal_beep(0);
    hal_backlight(0);
    GPIO_CLR(GPIOB) = BIT(6);
    for (uint32_t up = 0, down = 0;;) {
        hal_wdt_feed();
        delay_us(1000);
        if (hal_keys_raw() & KEY_POWER) { if (up > 50 && ++down > 50) SCB_AIRCR = 0x05FA0004u; }
        else { up++; down = 0; }
    }
}

/* The tick owns the keys, so a main loop that hangs cannot keep the instrument on: 6 s on the power key always ends in hal_off(). */
void SysTick_Handler(void)
{
    ms++;
    if (beep && !--beep) GPIO_CFGLR(GPIOB) = (GPIO_CFGLR(GPIOB) & ~0xFu) | 0x1u;
    if (keys_tick(&keys, hal_keys_raw())) hal_off();
}
/* TMR3 channel 3 on PB0: 3.99 kHz, 10 % duty.  Silent = plain output, low. */
void hal_beep(uint32_t t)
{
    uint32_t m = irq_save();
    beep = t;
    GPIO_CFGLR(GPIOB) = (GPIO_CFGLR(GPIOB) & ~0xFu) | (t ? 0x9u : 0x1u);
    irq_restore(m);
}
uint32_t hal_key_event(void) { uint32_t m = irq_save(), e = keys_event(&keys); irq_restore(m); return e; }

void hal_backlight(uint32_t percent)                /* TMR2 channel 3 on PB10, 4 kHz; 100 = steady level, no PWM */
{
    if (percent >= 100) {
        GPIO_SCR(GPIOB) = BIT(10);
        GPIO_CFGHR(GPIOB) = (GPIO_CFGHR(GPIOB) & ~(0xFu << 8)) | 0x1u << 8;
        return;
    }
    TMR_C3DT(TMR2) = percent * 3;
    GPIO_CFGHR(GPIOB) = (GPIO_CFGHR(GPIOB) & ~(0xFu << 8)) | 0x9u << 8;
}

static uint32_t adc1(uint32_t ch)
{
    uint32_t s = 0;
    ADC_OSQ3(ADC1) = ch;
    for (int i = 0; i < 8; i++) {
        ADC_CTRL2(ADC1) |= BIT(22);
        while (!(ADC_STS(ADC1) & BIT(1))) { }
        s += ADC_ODT(ADC1) & 0xFFF;
    }
    return s;
}
uint32_t hal_battery_mv(void)
{
    uint32_t ref = adc1(17), bat = adc1(1);
    return ref ? 2400u * bat / ref : 0;             /* 1.2 V reference, 1:2 divider */
}
uint32_t hal_reset_cause(void) { static uint32_t c; if (!c) { c = CRM_CTRLSTS >> 24 | 0x100; CRM_CTRLSTS |= BIT(24); } return c & 0xFF; }

static void clock_48mhz_hick(void)
{
    CRM_CTRL |= 1u;
    while (!(CRM_CTRL & 2u)) { }
    CRM_MISC1 |= BIT(25);                           /* HICK 48 MHz, not divided by 6 */
    CRM_MISC2 |= 3u << 4;                           /* step the frequency up smoothly */
    CRM_MISC2 |= BIT(9);                            /* HICK 48 MHz feeds the system clock */
    CRM_CFG = 0;                                    /* SCLK = HICK, AHB = APB1 = APB2 = 48 MHz, ADC = 24 MHz */
    while (CRM_CFG & 0xCu) { }
    CRM_MISC2 &= ~(3u << 4);
}

void board_init(void)
{
    WDT_CMD = 0x5555; WDT_DIV = 3; WDT_RLD = 2500;  /* 40 kHz / 32 / 2500 = 2 s */
    WDT_CMD = 0xAAAA; WDT_CMD = 0xCCCC;
    DEMCR |= BIT(24); DWT_CYCCNT = 0; DWT_CTRL |= 1;
    clock_48mhz_hick();
    CRM_AHBEN |= BIT(0) | BIT(1);                   /* DMA1, DMA2 */
    CRM_APB2EN |= BIT(0) | BIT(2) | BIT(3) | BIT(5) | BIT(9);   /* IOMUX, GPIOA, B, D, ADC1 */
    CRM_APB1EN |= BIT(0) | BIT(1);                  /* TMR2, TMR3 */
    IOMUX_REMAP7 = (IOMUX_REMAP7 & ~(7u << 16)) | 2u << 16;     /* SWD only: frees PA15, PB3, PB4 */
    IOMUX_REMAP7 |= BIT(20);                        /* PD0/PD1 as GPIO: there is no crystal */
    IOMUX_REMAP4 = (IOMUX_REMAP4 & ~(3u << 4)) | 2u << 4;       /* TMR2 channel 3 on PB10 */
    GPIO_CLR(GPIOB) = BIT(0);                       /* PB0 buzzer: held low, silent */
    GPIO_CFGLR(GPIOB) = (GPIO_CFGLR(GPIOB) & ~0xFu) | 0x1u;
    GPIO_SCR(GPIOD) = BIT(0);                       /* power key: input, pull-up */
    GPIO_CFGLR(GPIOD) = (GPIO_CFGLR(GPIOD) & ~0xFu) | 0x8u;
    GPIO_CLR(GPIOB) = BIT(7);                       /* M: input, pull-down */
    GPIO_CFGLR(GPIOB) = (GPIO_CFGLR(GPIOB) & ~(0xFu << 28)) | 0x8u << 28;
    GPIO_SCR(GPIOB) = 7u << 13;                     /* wheel: inputs, pull-up */
    GPIO_CFGHR(GPIOB) = (GPIO_CFGHR(GPIOB) & ~(0xFFFu << 20)) | 0x888u << 20;
    GPIO_CFGLR(GPIOA) &= ~(0xFFu);                  /* PA0, PA1 analog */
    TMR_PR(TMR2) = 299; TMR_DIV(TMR2) = 39; TMR_SWEVT(TMR2) = 1;
    TMR_CM2(TMR2) = 0x68; TMR_CCTRL(TMR2) = BIT(8); TMR_C3DT(TMR2) = 0; TMR_CTRL1(TMR2) = 0x81;
    TMR_PR(TMR3) = 600; TMR_DIV(TMR3) = 19; TMR_SWEVT(TMR3) = 1;
    TMR_CM2(TMR3) = 0x68; TMR_CCTRL(TMR3) = BIT(8); TMR_C3DT(TMR3) = 60; TMR_CTRL1(TMR3) = 0x81;
    hal_backlight(0);
    ADC_SPT1(ADC1) = 7u << 21; ADC_SPT2(ADC1) = 7u << 3; ADC_OSQ1(ADC1) = 0;   /* channels 17 and 1: 239.5 cycles */
    ADC_CTRL2(ADC1) = BIT(0) | 7u << 17 | BIT(20) | BIT(23);    /* on, software trigger, reference on */
    delay_us(20);
    ADC_CTRL2(ADC1) |= BIT(3); while (ADC_CTRL2(ADC1) & BIT(3)) { }
    ADC_CTRL2(ADC1) |= BIT(2); while (ADC_CTRL2(ADC1) & BIT(2)) { }
    (void)hal_reset_cause();
    keys_init(&keys, hal_keys_raw());
    SCB_SHPR3 |= 0xF0u << 24;                       /* SysTick: lowest priority */
    SYST_RVR = 48000000u / 1000u - 1; SYST_CVR = 0; SYST_CSR = 7;
}
