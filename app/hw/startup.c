/* Vector table and reset code. The power latch PB6 is raised first: the supply holds only while the user keeps the
 * power key down or PB6 is high, and the bootloader does not raise it before it jumps here. */
#include <stdint.h>
#include "at32f403a.h"

extern uint32_t _estack, _sidata, _sdata, _edata, _sbss, _ebss;
int main(void);
void SysTick_Handler(void);
void USB_Handler(void);
void DMA2_CH4_5_Handler(void);

static void Fault_Handler(void)
{
    for (;;) { }                       /* the watchdog resets after about 2 s; the bootloader key still works */
}
static void Default_Handler(void) { for (;;) { } }

void Reset_Handler(void)
{
    CRM_APB2EN |= 1u << 3;                                         /* GPIOB clock */
    GPIO_SCR(GPIOB) = 1u << 6;                                     /* PB6 = 1 before it becomes an output */
    GPIO_CFGLR(GPIOB) = (GPIO_CFGLR(GPIOB) & ~(0xFu << 24)) | (0x1u << 24);   /* PB6 push-pull output */
    SCB_VTOR = 0x08006000u;
    SCB_CPACR |= 0xFu << 20;                                       /* FPU on */
    for (uint32_t *s = &_sidata, *d = &_sdata; d < &_edata;) *d++ = *s++;
    for (uint32_t *d = &_sbss; d < &_ebss;) *d++ = 0;
    main();
    for (;;) { }
}

__attribute__((section(".vectors"), used))
static void (*const vectors[16 + 80])(void) = {
    (void (*)(void))&_estack, Reset_Handler,
    Fault_Handler, Fault_Handler, Fault_Handler, Fault_Handler, Fault_Handler,   /* NMI, HardFault, MemManage, Bus, Usage */
    0, 0, 0, 0, Default_Handler, Default_Handler, 0, Default_Handler,
    SysTick_Handler,
    [16 ... 34] = Default_Handler,
    [16 + IRQ_USB_H] = USB_Handler, [16 + IRQ_USB_L] = USB_Handler,
    [37 ... 57] = Default_Handler,
    [16 + IRQ_USB_WAKE] = USB_Handler,
    [59 ... 74] = Default_Handler,
    [16 + IRQ_DMA2_CH4_5] = DMA2_CH4_5_Handler,
    [76 ... 95] = Default_Handler,
};
