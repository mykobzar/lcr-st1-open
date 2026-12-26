/* The true frequency of the generator.  The RC clock can be 1 % off by itself and stays within 0.1 % while the USB frames trim it,
 * and the error goes straight into C and L.  With a PC connected both states are measured against its 1 ms frames;
 * the error of the free clock is stored and used without a PC. */
#ifndef CLOCK_H
#define CLOCK_H
#include <stdbool.h>
#include <stdint.h>
void clock_init(void);                              /* after inst_init() */
bool clock_step(bool idle);                         /* idle: the free clock may be measured (1 s).  true, once: a new value waits to be stored */
void clock_store(void);                             /* only this value is written, over what is stored; nothing without a stored record */
float clock_ratio(void);                            /* true frequency / nominal frequency */
#endif
