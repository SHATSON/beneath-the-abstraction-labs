/* main.c - proves that the startup code did its job. */
#include "uart.h"

uint32_t initialised = 0xC0FFEE42;     /* .data: value must be copied from flash */
uint32_t zeroed[4];                    /* .bss: must read as zero */
static uint32_t ctor_ran;              /* .bss, set by a constructor */
__attribute__((constructor)) static void early(void) { ctor_ran = 0x600D; }

int main(void) {
    extern uint32_t __data_load, __stack_top;
    uint32_t sp; __asm volatile ("mov %0, sp" : "=r"(sp));
    puts_("initialised = 0x"); puthex(initialised);
    puts_("\nzeroed      = 0x"); puthex(zeroed[0] | zeroed[1] | zeroed[2] | zeroed[3]);
    puts_("\nctor_ran    = 0x"); puthex(ctor_ran);
    puts_("\n&initialised= 0x"); puthex((uint32_t)&initialised);
    puts_("  (loaded from 0x"); puthex((uint32_t)&__data_load);
    puts_(")\nsp          = 0x"); puthex(sp);
    puts_("  (stack top 0x"); puthex((uint32_t)&__stack_top); puts_(")\n");
    return 0;
}
