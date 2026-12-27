/* startup.c - minimal Cortex-M33 startup for Lab 5 (same pattern as Lab 2). */
#include <stdint.h>
extern uint32_t __data_start, __data_end, __data_load, __bss_start, __bss_end, __stack_top;
int main(void);
void Reset_Handler(void) {
    uint32_t *s = &__data_load, *d = &__data_start;
    while (d < &__data_end) *d++ = *s++;
    for (d = &__bss_start; d < &__bss_end; ) *d++ = 0;
    main();
    for (;;) __asm volatile ("wfi");
}
void Default_Handler(void) { for (;;) { } }
__attribute__((section(".isr_vector"), used))
void (* const vectors[16])(void) = { (void (*)(void))&__stack_top, Reset_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, Default_Handler };
