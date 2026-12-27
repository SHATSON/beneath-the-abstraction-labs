/* common.h - MPS2 AN385 (Cortex-M3) registers and the firmware slot layout for Lab 12. */
#include <stdint.h>
#define REG(a) (*(volatile uint32_t *)(a))
/* CMSDK UART0 */
#define UART_DATA  REG(0x40004000)
#define UART_STATE REG(0x40004004)    /* bit 0 TX full, bit 1 RX full */
#define UART_CTRL  REG(0x40004008)    /* bit 0 TX enable, bit 1 RX enable */
#define UART_BAUD  REG(0x40004010)
/* System control */
#define SCB_VTOR   REG(0xE000ED08)
#define SCB_AIRCR  REG(0xE000ED0C)
#define SCB_SCR    REG(0xE000ED10)    /* bit 2 SLEEPDEEP */
#define SYST_CSR   REG(0xE000E010)
#define SYST_RVR   REG(0xE000E014)
#define SYST_CVR   REG(0xE000E018)
/* Firmware slots in the board's SSRAM, which plays the part of flash here */
#define SLOT_A     0x00004000u
#define SLOT_B     0x00040000u
#define SLOT_SIZE  0x0003C000u
#define IMG_MAGIC  0x31474D49u         /* "IMG1" */
#define VT_OFFSET  0x100u              /* vector table follows the header, 256-byte aligned */
typedef struct { uint32_t magic, version, length, crc; } img_hdr_t;

static inline void putc_(char c) { while (UART_STATE & 1) { } UART_DATA = (uint8_t)c; }
static inline void puts_(const char *s) { while (*s) putc_(*s++); }
static inline void putdec(uint32_t v) { char b[11]; int i = 10; b[i] = 0; do { b[--i] = '0' + v % 10; v /= 10; } while (v); puts_(&b[i]); }
static inline uint32_t crc32(const uint8_t *p, uint32_t n) {     /* same as zlib.crc32 */
    uint32_t c = 0xFFFFFFFFu;
    while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & -(c & 1)); }
    return ~c;
}
