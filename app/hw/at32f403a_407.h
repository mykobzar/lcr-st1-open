/* What TinyUSB's fsdev port needs from the vendor header, nothing more. Addresses: RM_AT32F403A_407, table 1-1 and 9-1. */
#ifndef AT32F403A_407_H
#define AT32F403A_407_H
#include <stdint.h>
#define APB1PERIPH_BASE 0x40000000UL
typedef enum { USBFS_H_CAN1_TX_IRQn = 19, USBFS_L_CAN1_RX0_IRQn = 20, USBFSWakeUp_IRQn = 42, USBFS_MAPH_IRQn = 73, USBFS_MAPL_IRQn = 74 } IRQn_Type;
static inline void NVIC_EnableIRQ(IRQn_Type n) { *(volatile uint32_t *)(0xE000E100 + 4 * ((uint32_t)n >> 5)) = 1u << (n & 31); }
static inline void NVIC_DisableIRQ(IRQn_Type n)
{
    *(volatile uint32_t *)(0xE000E180 + 4 * ((uint32_t)n >> 5)) = 1u << (n & 31);
    __asm__ volatile("dsb\n isb" ::: "memory");
}
typedef struct { uint32_t r[23]; struct { uint32_t usbintmap : 1, pad : 31; } intmap_bit; } crm_stub;   /* CRM_INTMAP: offset 0x5C, bit 0 */
#define CRM ((volatile crm_stub *)0x40021000)
#endif
