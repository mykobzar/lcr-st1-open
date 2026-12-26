/* Register map of the AT32F403A, only what this firmware uses. Names follow the Artery reference manual RM_AT32F403A_407. */
#ifndef AT32F403A_H
#define AT32F403A_H
#include <stdint.h>
#define REG(a) (*(volatile uint32_t *)(a))
#define BIT(n) (1u << (n))

#define CRM_CTRL    REG(0x40021000)
#define CRM_CFG     REG(0x40021004)
#define CRM_AHBEN   REG(0x40021014)
#define CRM_APB2EN  REG(0x40021018)
#define CRM_APB1EN  REG(0x4002101C)
#define CRM_CTRLSTS REG(0x40021024)
#define CRM_MISC1   REG(0x40021030)
#define CRM_MISC2   REG(0x40021054)

#define IOMUX_REMAP4 REG(0x40010024)
#define IOMUX_REMAP7 REG(0x40010030)

#define GPIOA 0x40010800u
#define GPIOB 0x40010C00u
#define GPIOD 0x40011400u
#define GPIO_CFGLR(p) REG((p) + 0x00)
#define GPIO_CFGHR(p) REG((p) + 0x04)
#define GPIO_IDT(p)   REG((p) + 0x08)
#define GPIO_SCR(p)   REG((p) + 0x10)
#define GPIO_CLR(p)   REG((p) + 0x14)

#define WDT_CMD REG(0x40003000)
#define WDT_DIV REG(0x40003004)
#define WDT_RLD REG(0x40003008)

#define TMR2 0x40000000u
#define TMR3 0x40000400u
#define TMR5 0x40000C00u
#define TMR8 0x40013400u
#define TMR_CTRL1(t)  REG((t) + 0x00)
#define TMR_CTRL2(t)  REG((t) + 0x04)
#define TMR_STCTRL(t) REG((t) + 0x08)
#define TMR_ISTS(t)   REG((t) + 0x10)
#define TMR_SWEVT(t)  REG((t) + 0x14)
#define TMR_CM2(t)    REG((t) + 0x1C)
#define TMR_CCTRL(t)  REG((t) + 0x20)
#define TMR_CVAL(t)   REG((t) + 0x24)
#define TMR_DIV(t)    REG((t) + 0x28)
#define TMR_PR(t)     REG((t) + 0x2C)
#define TMR_C3DT(t)   REG((t) + 0x3C)

#define ADC1 0x40012400u
#define ADC3 0x40013C00u
#define ADC_STS(a)   REG((a) + 0x00)
#define ADC_CTRL1(a) REG((a) + 0x04)
#define ADC_CTRL2(a) REG((a) + 0x08)
#define ADC_SPT1(a)  REG((a) + 0x0C)
#define ADC_SPT2(a)  REG((a) + 0x10)
#define ADC_OSQ1(a)  REG((a) + 0x2C)
#define ADC_OSQ3(a)  REG((a) + 0x34)
#define ADC_ODT(a)   REG((a) + 0x4C)

#define DAC_CTRL    REG(0x40007400)
#define DAC_D1DTH12R 0x40007408u

#define DMA2 0x40020400u
#define DMA_STS(d) REG((d) + 0x00)
#define DMA_CLR(d) REG((d) + 0x04)
#define DMA_CTRL(d, ch)  REG((d) + 0x08 + 20 * ((ch) - 1))
#define DMA_DTCNT(d, ch) REG((d) + 0x0C + 20 * ((ch) - 1))
#define DMA_PADDR(d, ch) REG((d) + 0x10 + 20 * ((ch) - 1))
#define DMA_MADDR(d, ch) REG((d) + 0x14 + 20 * ((ch) - 1))

#define SPI3_CTRL1 REG(0x40003C00)
#define SPI3_CTRL2 REG(0x40003C04)
#define SPI3_STS   REG(0x40003C08)
#define SPI3_DT    REG(0x40003C0C)

#define USB_SOFRNUM REG(0x40005C48)          /* frame number of the last start of frame, bits 0..10 */
#define ACC_CTRL1 REG(0x40015804)
#define ACC_CTRL2 REG(0x40015808)
#define ACC_C1    REG(0x4001580C)
#define ACC_C2    REG(0x40015810)
#define ACC_C3    REG(0x40015814)

#define SCB_AIRCR REG(0xE000ED0C)
#define SCB_VTOR  REG(0xE000ED08)
#define SCB_CPACR REG(0xE000ED88)
#define SCB_SHPR3 REG(0xE000ED20)
#define SYST_CSR  REG(0xE000E010)
#define SYST_RVR  REG(0xE000E014)
#define SYST_CVR  REG(0xE000E018)
#define DEMCR     REG(0xE000EDFC)
#define DWT_CTRL  REG(0xE0001000)
#define DWT_CYCCNT REG(0xE0001004)
#define NVIC_ISER(n) REG(0xE000E100 + 4 * ((n) >> 5))
#define NVIC_ICER(n) REG(0xE000E180 + 4 * ((n) >> 5))
#define NVIC_IPR(n) (*(volatile uint8_t *)(0xE000E400 + (n)))
enum { IRQ_USB_H = 19, IRQ_USB_L = 20, IRQ_USB_WAKE = 42, IRQ_DMA2_CH4_5 = 59 };

static inline uint32_t irq_save(void) { uint32_t m; __asm__ volatile("mrs %0, primask\n cpsid i" : "=r"(m) :: "memory"); return m; }
static inline void irq_restore(uint32_t m) { __asm__ volatile("msr primask, %0" :: "r"(m) : "memory"); }
#endif
