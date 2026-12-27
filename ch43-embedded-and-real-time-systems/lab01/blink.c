/* blink.c - bare-metal LED blink on the Stellaris LM3S6965 (Cortex-M3), registers only.
   The board's user LED is on port F, pin 0. No startup code: the vector table is two words. */
#include <stdint.h>

#define REG(addr) (*(volatile uint32_t *)(addr))
#define SYSCTL_RCGC2   REG(0x400FE108)      /* run-mode clock gating for GPIO ports */
#define GPIOF_BASE     0x40025000u
#define GPIOF_DIR      REG(GPIOF_BASE + 0x400)
#define GPIOF_DEN      REG(GPIOF_BASE + 0x51C)
#define GPIOF_DATA_PF0 REG(GPIOF_BASE + (0x01u << 2))   /* address-masked data: only bit 0 */

static void delay(volatile uint32_t n) { while (n--) { } }

void reset_handler(void) {
    SYSCTL_RCGC2 |= 1u << 5;                 /* clock port F */
    (void)SYSCTL_RCGC2;                      /* a few cycles before the port responds */
    GPIOF_DIR |= 1u << 0;                    /* PF0 is an output */
    GPIOF_DEN |= 1u << 0;                    /* digital enable */
    for (int i = 0; i < 6; i++) {
        GPIOF_DATA_PF0 ^= 1u;                /* toggle the LED */
        delay(200000);
    }
    for (;;) { }
}

/* Word 0: initial stack pointer (top of the 64 KB SRAM). Word 1: reset vector. */
__attribute__((section(".vectors"), used))
static const uintptr_t vectors[2] = { 0x20010000u, (uintptr_t)reset_handler };
