/* uart.h - polled output on the LM3S6965's UART0 (an Arm PL011). */
#include <stdint.h>
#define UART0_DR (*(volatile uint32_t *)0x4000C000)
#define UART0_FR (*(volatile uint32_t *)0x4000C018)
static inline void putc_(char c) { while (UART0_FR & (1u << 5)) { } UART0_DR = (uint32_t)c; }  /* wait while TX FIFO full */
static inline void puts_(const char *s) { while (*s) putc_(*s++); }
static inline void puthex(uint32_t v) { for (int i = 28; i >= 0; i -= 4) putc_("0123456789abcdef"[(v >> i) & 15]); }
