/* The only code that writes flash.  It takes the number of a copy, never an address: the two pages of the stored record at 0x080FC000 and
 * 0x080FC800, which the factory firmware does not use.  The boot loader, the option bytes and the factory settings page cannot be named.
 * Errata ES0002 1.12.2: nothing may run from or read the slow flash area during an erase, so the routine lives in RAM, interrupts off. */
#include "at32f403a.h"
#include "board.h"
#include "hal.h"

#define PAGE_A 0x080FC000u
#define PAGE_B 0x080FC800u
#define WORDS 512u
#define F2_UNLOCK REG(0x40022044)
#define F2_STS    REG(0x4002204C)                   /* 0 busy, 2 program error, 4 protection error, 5 done */
#define F2_CTRL   REG(0x40022050)                   /* 0 program, 1 sector erase, 6 start, 7 lock */
#define F2_ADDR   REG(0x40022054)
#define ERRORS (BIT(2) | BIT(4))

const uint32_t *hal_store_page(uint32_t copy) { return (const uint32_t *)(copy ? PAGE_B : PAGE_A); }

__attribute__((section(".ramfunc"), noinline, long_call, optimize("no-tree-loop-distribute-patterns")))
static uint32_t write_page(uint32_t copy, const uint32_t *w)
{
    uint32_t at, err;
    if (copy > 1) return 1;
    at = copy ? PAGE_B : PAGE_A;
    WDT_CMD = 0xAAAA;                               /* 2 s; the erase takes 0.5 s at most */
    F2_UNLOCK = 0x45670123u; F2_UNLOCK = 0xCDEF89ABu;
    while (F2_STS & 1u) { }
    F2_STS = ERRORS | BIT(5);
    F2_ADDR = at;
    F2_CTRL = BIT(1);
    F2_CTRL = BIT(1) | BIT(6);
    __asm__ volatile("dsb");
    while (F2_STS & 1u) { }
    WDT_CMD = 0xAAAA;
    err = F2_STS & ERRORS;
    F2_CTRL = 0;
    if (!err) {
        F2_CTRL = BIT(0);
        for (uint32_t i = 0; i < WORDS && !err; i++) {
            if (w[i] == ~0u) continue;              /* erased already */
            *(volatile uint32_t *)(at + 4 * i) = w[i];
            __asm__ volatile("dsb");
            while (F2_STS & 1u) { }
            err = F2_STS & ERRORS;
        }
        F2_CTRL = 0;
    }
    F2_CTRL = BIT(7);                               /* locked again */
    WDT_CMD = 0xAAAA;
    return err;
}

bool hal_store_write(uint32_t copy, const uint32_t *words)
{
    if (copy > 1) return false;
    uint32_t m = hal_lock(), err = write_page(copy, words);
    hal_unlock(m);
    if (err) return false;
    for (uint32_t i = 0; i < WORDS; i++) if (((const volatile uint32_t *)hal_store_page(copy))[i] != words[i]) return false;
    return true;
}
