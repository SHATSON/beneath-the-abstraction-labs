/* startup.c - the code that runs between reset and main() on a Cortex-M3. */
#include <stdint.h>

extern uint32_t __data_start, __data_end, __data_load, __bss_start, __bss_end, __stack_top;
extern void (*__init_array_start[])(void), (*__init_array_end[])(void);
int main(void);

void Reset_Handler(void) {
    uint32_t *src = &__data_load, *dst = &__data_start;
    while (dst < &__data_end) *dst++ = *src++;           /* copy initialised data to SRAM */
    for (dst = &__bss_start; dst < &__bss_end; ) *dst++ = 0;   /* zero .bss */
    for (void (**f)(void) = __init_array_start; f < __init_array_end; f++) (*f)();
    main();
    for (;;) __asm volatile ("wfi");                     /* main returned: sleep forever */
}

void Default_Handler(void) {                             /* unexpected exception: stop here */
    for (;;) { }
}
/* Every handler is a weak alias: define a function with the same name to override it. */
#define WEAK __attribute__((weak, alias("Default_Handler")))
void NMI_Handler(void) WEAK;        void HardFault_Handler(void) WEAK;
void MemManage_Handler(void) WEAK;  void BusFault_Handler(void) WEAK;
void UsageFault_Handler(void) WEAK; void SVC_Handler(void) WEAK;
void DebugMon_Handler(void) WEAK;   void PendSV_Handler(void) WEAK;
void SysTick_Handler(void) WEAK;    void UART0_IRQHandler(void) WEAK;
void GPIOF_IRQHandler(void) WEAK;   void TIMER0A_IRQHandler(void) WEAK;

__attribute__((section(".isr_vector"), used))
void (* const vectors[16 + 43])(void) = {
    (void (*)(void))&__stack_top,   /*  0: initial SP */
    Reset_Handler,                  /*  1 */
    NMI_Handler, HardFault_Handler, MemManage_Handler, BusFault_Handler, UsageFault_Handler,
    0, 0, 0, 0,                     /*  7-10: reserved */
    SVC_Handler, DebugMon_Handler, 0, PendSV_Handler, SysTick_Handler,
    [16 + 5]  = UART0_IRQHandler,   /* IRQ 5  */
    [16 + 19] = TIMER0A_IRQHandler, /* IRQ 19 */
    [16 + 30] = GPIOF_IRQHandler,   /* IRQ 30 */
};
