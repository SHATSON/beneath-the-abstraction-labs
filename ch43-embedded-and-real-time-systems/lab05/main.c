/* main.c - send a 4 KB block over UART0 twice: by the CPU (programmed I/O) and by the PL081 DMA. */
#include <stdint.h>
#define REG(a) (*(volatile uint32_t *)(a))
/* CMSDK APB UART0 at its non-secure address (see main) */
#define UART_DATA  REG(0x40200000)
#define UART_STATE REG(0x40200004)     /* bit 0: TX buffer full */
#define UART_CTRL  REG(0x40200008)     /* bit 0: TX enable */
#define UART_BAUD  REG(0x40200010)
/* SSE-200 secure privilege control block: which expansion APB peripherals are non-secure */
#define SPC_APBNSPPCEXP1 REG(0x50080084)
#define SAU_CTRL         REG(0xE000EDD0)
/* PL081 DMA controller 0, secure alias */
#define DMA        0x50110000u
#define DMA_TCSTAT REG(DMA + 0x004)    /* terminal-count interrupt status */
#define DMA_TCCLR  REG(DMA + 0x008)
#define DMA_CONFIG REG(DMA + 0x030)    /* bit 0: controller enable */
#define C0_SRC     REG(DMA + 0x100)
#define C0_DST     REG(DMA + 0x104)
#define C0_LLI     REG(DMA + 0x108)
#define C0_CTRL    REG(DMA + 0x10C)
#define C0_CFG     REG(DMA + 0x110)

static char block[4096];

static void pio_puts(const char *s) { while (*s) { while (UART_STATE & 1) { } UART_DATA = (uint8_t)*s++; } }

__attribute__((noinline)) void send_pio(const char *buf, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) {
        while (UART_STATE & 1) { }     /* the CPU waits for every single byte */
        UART_DATA = (uint8_t)buf[i];
    }
}

__attribute__((noinline)) void send_dma(const char *buf, uint32_t n) {
    DMA_CONFIG = 1;
    C0_SRC = (uint32_t)buf;
    C0_DST = (uint32_t)&UART_DATA;
    C0_LLI = 0;                                   /* single block, no linked list */
    C0_CTRL = (n & 0xFFF)                         /* transfer size, in source-width units */
            | (1u << 26)                          /* source increment; destination fixed */
            | (1u << 31);                         /* terminal-count interrupt flag */
    C0_CFG = 1                                    /* enable channel; flow control 000 = memory to memory */
           | (1u << 15);                          /* ITC: let terminal count reach the status register */
}

int main(void) {
    SAU_CTRL = 2;                                 /* ALLNS: let the IDAU decide; 0x4xxxxxxx is non-secure */
    SPC_APBNSPPCEXP1 |= 1u << 5;                  /* UART0 accepts non-secure accesses, like the DMA's */
    UART_BAUD = 16; UART_CTRL = 1;
    for (int i = 0; i < 4095; i++) block[i] = (i % 64 == 63) ? '\n' : 'A' + (i / 64) % 26;
    pio_puts("--- PIO ---\n");
    send_pio(block, 4095);
    pio_puts("--- DMA ---\n");
    send_dma(block, 4095);
    while (!(DMA_TCSTAT & 1)) { __asm volatile ("wfe"); }  /* wait for terminal count */
    DMA_TCCLR = 1;
    pio_puts("--- done ---\n");
    return 0;
}
