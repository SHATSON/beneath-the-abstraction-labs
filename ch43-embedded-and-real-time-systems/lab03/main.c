/* main.c - SysTick ticks, nested interrupts by priority, and tail-chaining on a Cortex-M3. */
#include "uart.h"
#include "nvic.h"

#define IRQ_UART0 5      /* used here only as two spare interrupt lines we can trigger */
#define IRQ_GPIOF 30
static void putdec(uint32_t v) { char b[11]; int i = 10; b[i] = 0; do { b[--i] = '0' + v % 10; v /= 10; } while (v); puts_(&b[i]); }

static volatile uint32_t ticks;
static char order[16]; static volatile int n;
static void mark(char c) { order[n++] = c; }

void SysTick_Handler(void) { ticks++; }

volatile int nest = 1;                  /* part 2 nests; part 3 does not */
void GPIOF_IRQHandler(void) {           /* LOW priority (0xC0) */
    mark('L');
    if (nest) NVIC_STIR = IRQ_UART0;    /* raise a HIGH priority interrupt from inside this one */
    mark('l');
}
void UART0_IRQHandler(void) { mark('H'); }   /* HIGH priority (0x40) */

int main(void) {
    /* 1. SysTick: interrupt every 10,000 processor-clock counts; sleep between ticks */
    SYST_RVR = 10000 - 1; SYST_CVR = 0; SYST_CSR = 7;     /* enable | tickint | clksource=cpu */
    while (ticks < 5) __asm volatile ("wfi");
    SYST_CSR = 0;
    puts_("ticks after 5 sleeps: "); putdec(ticks); puts_("\n");

    /* 2. Nesting: lower number = more urgent */
    NVIC_IPR(IRQ_GPIOF) = 0xC0; NVIC_IPR(IRQ_UART0) = 0x40;
    NVIC_IPR(IRQ_GPIOF + 1) = 0xFF;
    puts_("IPR readback after writing 0xFF: 0x"); puthex(NVIC_IPR(IRQ_GPIOF + 1)); puts_("\n");
    NVIC_ISER0 = (1u << IRQ_GPIOF) | (1u << IRQ_UART0);
    NVIC_STIR = IRQ_GPIOF;
    __asm volatile ("dsb; isb");
    order[n] = 0; puts_("nested:      "); puts_(order); puts_("\n");

    /* 3. Tail-chaining: pend both with interrupts masked, then unmask */
    n = 0; nest = 0;
    __asm volatile ("cpsid i");
    NVIC_STIR = IRQ_GPIOF; NVIC_STIR = IRQ_UART0;
    __asm volatile ("cpsie i; isb");
    order[n] = 0; puts_("tail-chained: "); puts_(order); puts_("\n");
    return 0;
}
