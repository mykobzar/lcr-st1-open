#ifndef BOARD_H
#define BOARD_H
#include <stdint.h>
#include "hal.h"
void board_init(void);              /* watchdog, 48 MHz clock, pins, 1 ms tick */
void delay_us(uint32_t us);         /* busy wait, up to 80 s */
#endif
