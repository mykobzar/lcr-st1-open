/* Generator (TMR5 -> DAC1, DMA2 channel 3) and sampler (TMR8 -> ADC3, DMA2 channel 5). TMR5 is a slave in trigger mode on
 * IS3 = TMR8 (reference manual table 14-3), so the first ADC tick starts the DAC clock: both run from the same 48 MHz and the
 * phase of buffer index 0 is the same after every start. Both DMA channels are circular; no interrupt starts anything. */
#include "at32f403a.h"
#include "board.h"
#include "sig_hw.h"

static uint16_t buf[SIG_BUF] __attribute__((aligned(4)));
static uint8_t next;                                /* the half that must come now */

uint32_t hal_lock(void) { return irq_save(); }
void hal_unlock(uint32_t m) { irq_restore(m); }
uint32_t hal_sig_pos(void) { return (SIG_BUF - DMA_DTCNT(DMA2, 5)) % SIG_BUF; }
void hal_sig_range(uint32_t range) { if (range) GPIO_SCR(GPIOA) = BIT(3); else GPIO_CLR(GPIOA) = BIT(3); }

void hal_sig_pga(uint32_t ch, uint32_t gain)        /* PGA112: 16 bits, MSB first, taken on the rising clock edge */
{
    uint32_t w = 0x2A00u | gain << 4 | ch;
    GPIO_CLR(GPIOA) = BIT(5) | BIT(6);
    for (int i = 15; i >= 0; i--) {
        if (w >> i & 1) GPIO_SCR(GPIOA) = BIT(7); else GPIO_CLR(GPIOA) = BIT(7);
        __asm__ volatile("nop\n nop\n nop\n nop");
        GPIO_SCR(GPIOA) = BIT(6);
        __asm__ volatile("nop\n nop\n nop\n nop");
        GPIO_CLR(GPIOA) = BIT(6);
    }
    GPIO_SCR(GPIOA) = BIT(5);
}

void DMA2_CH4_5_Handler(void)
{
    uint32_t f = DMA_STS(DMA2) >> 17 & 3;           /* bit 0 full transfer, bit 1 half */
    DMA_CLR(DMA2) = 0xFu << 16;
    if (!f) return;
    uint32_t which = f == 3 ? next : f == 1;        /* both flags: a half was missed */
    bool lost = f == 3 || which != next;
    if ((hal_sig_pos() < SIG_HALF) != (which == 1)) lost = true;   /* the DMA is already back in this half */
    next = !which;
    sig_half(buf + which * SIG_HALF, which, lost);
}

void sig_hw_init(void)
{
    CRM_APB1EN |= BIT(3) | BIT(29);                 /* TMR5, DAC */
    CRM_APB2EN |= BIT(13) | BIT(15);                /* TMR8, ADC3 */
    GPIO_CLR(GPIOA) = BIT(3) | BIT(6) | BIT(7); GPIO_SCR(GPIOA) = BIT(5);
    /* PA3 range, PA5..PA7 PGA: outputs; PA4 DAC: analog */
    GPIO_CFGLR(GPIOA) = (GPIO_CFGLR(GPIOA) & ~0xFFFFF000u) | 0x11101000u;
    ADC_CTRL1(ADC3) = 0; ADC_OSQ1(ADC3) = 0; ADC_OSQ3(ADC3) = 0;    /* channel 0; the sample time is set in hal_sig_start */
    ADC_CTRL2(ADC3) = BIT(0) | 4u << 17 | BIT(20);  /* on, trigger = TMR8 TRGOUT */
    delay_us(20);
    ADC_CTRL2(ADC3) |= BIT(3); while (ADC_CTRL2(ADC3) & BIT(3)) { }
    ADC_CTRL2(ADC3) |= BIT(2); while (ADC_CTRL2(ADC3) & BIT(2)) { }
    TMR_CTRL2(TMR8) = 0x20; TMR_CTRL2(TMR5) = 0x20; /* trigger output = overflow */
    NVIC_IPR(IRQ_DMA2_CH4_5) = 0x40;
    NVIC_ISER(IRQ_DMA2_CH4_5) = BIT(IRQ_DMA2_CH4_5 & 31);
}

/* The sampling capacitor needs time: the data sheet (table 52) allows 1.5 cycles only for sources under 100 ohm.  Longest time that
 * fits between two samples: 41.5 cycles at 125 ticks, 13.5 at 75. */
static uint8_t spt_max = 7, adc_div;
void hal_sig_adc(uint32_t spt, uint32_t div) { spt_max = (uint8_t)spt; adc_div = (uint8_t)div; }
static uint32_t sample_code(uint32_t ticks)
{
    static const uint16_t twice[8] = { 3, 15, 27, 57, 83, 111, 143, 479 };          /* cycles x 2 */
    uint32_t s = spt_max;
    while (s && (twice[s] + 25u) * (adc_div + 1u) + 4 > ticks) s--;                 /* + 12.5 cycles; one cycle = 2 (div + 1) ticks */
    return s;
}

void hal_sig_start(uint32_t adc_ticks, uint32_t dac_ticks, const uint16_t *dac, uint32_t ndac)
{
    NVIC_ICER(IRQ_DMA2_CH4_5) = BIT(IRQ_DMA2_CH4_5 & 31);
    TMR_CTRL1(TMR8) = 0;
    TMR_STCTRL(TMR5) = 0;
    TMR_CTRL1(TMR5) = 0;
    delay_us(5);                                    /* the last conversion ends */
    ADC_CTRL2(ADC3) &= ~BIT(8);
    DAC_CTRL = 0x001D & ~BIT(2);                    /* on, buffered, trigger off, DMA off */
    DMA_CTRL(DMA2, 3) = 0; DMA_CTRL(DMA2, 5) = 0;
    CRM_CFG = (CRM_CFG & ~(3u << 14)) | (uint32_t)adc_div << 14;
    ADC_SPT2(ADC3) = sample_code(adc_ticks);
    (void)ADC_ODT(ADC3);
    DMA_CLR(DMA2) = 0xFu << 16 | 0xFu << 8;
    DMA_DTCNT(DMA2, 5) = SIG_BUF; DMA_PADDR(DMA2, 5) = ADC3 + 0x4C; DMA_MADDR(DMA2, 5) = (uint32_t)buf;
    DMA_CTRL(DMA2, 5) = 0x35A7;                     /* highest priority, 16 bit, circular, half and full interrupts */
    DMA_DTCNT(DMA2, 3) = ndac; DMA_PADDR(DMA2, 3) = DAC_D1DTH12R; DMA_MADDR(DMA2, 3) = (uint32_t)dac;
    DMA_CTRL(DMA2, 3) = 0x25B1;                     /* high priority, memory to DAC, 16 bit, circular */
    *(volatile uint32_t *)DAC_D1DTH12R = dac[0];
    DAC_CTRL = 0x101D;                              /* trigger = TMR5 TRGOUT, DMA on */
    ADC_CTRL2(ADC3) |= BIT(8);
    TMR_PR(TMR8) = adc_ticks - 1; TMR_CVAL(TMR8) = 0; TMR_DIV(TMR8) = 0; TMR_ISTS(TMR8) = 0;
    TMR_PR(TMR5) = dac_ticks - 1; TMR_CVAL(TMR5) = 0; TMR_DIV(TMR5) = 0; TMR_ISTS(TMR5) = 0;
    TMR_STCTRL(TMR5) = 0x36;                        /* slave: start on the TMR8 trigger output */
    next = 0;
    NVIC_ISER(IRQ_DMA2_CH4_5) = BIT(IRQ_DMA2_CH4_5 & 31);
    TMR_CTRL1(TMR8) = 1;
}
