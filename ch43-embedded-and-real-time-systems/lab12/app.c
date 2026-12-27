/* app.c - the sensor node application: sample a TMP105 every 100 ms, sleep in between,
   and accept a new firmware image over the UART into the other slot. */
#include "common.h"
#ifndef VERSION
#define VERSION 1
#endif
#define SLOT_SELF  APP_SLOT                       /* set by the build: where this copy runs */
#define SLOT_OTHER (APP_SLOT == SLOT_A ? SLOT_B : SLOT_A)

/* ---- bit-banged I2C on the AN385's SBCon controller (shield 1): bit 0 SCL, bit 1 SDA ---- */
#define I2C_READ  REG(0x4002A000)
#define I2C_SET   REG(0x4002A000)
#define I2C_CLR   REG(0x4002A004)
static void scl(int v) { if (v) I2C_SET = 1; else I2C_CLR = 1; }
static void sda(int v) { if (v) I2C_SET = 2; else I2C_CLR = 2; }
static int  sda_in(void) { return (I2C_READ >> 1) & 1; }
static void start(void) { sda(1); scl(1); sda(0); scl(0); }
static void stop(void)  { sda(0); scl(1); sda(1); }
static int put(uint8_t b) {                       /* returns 1 if the device acknowledged */
    for (int i = 7; i >= 0; i--) { sda(b >> i & 1); scl(1); scl(0); }
    sda(1); scl(1); int ack = !sda_in(); scl(0);
    return ack;
}
static uint8_t get(int ack) {
    uint8_t b = 0; sda(1);
    for (int i = 0; i < 8; i++) { scl(1); b = (uint8_t)(b << 1 | sda_in()); scl(0); }
    sda(!ack); scl(1); scl(0); sda(1);
    return b;
}
static int read_temp(int16_t *raw) {               /* TMP105 at 0x48: pointer 0, then 2 bytes */
    start(); int ok = put(0x48 << 1) && put(0); stop();
    start(); ok = ok && put(0x48 << 1 | 1);
    uint8_t hi = get(1), lo = get(0); stop();
    *raw = (int16_t)(hi << 8 | lo);
    return ok;
}

/* ---- firmware update: receive header + image, write the image, verify, write the header last ---- */
static uint8_t rx(void) { while (!(UART_STATE & 2)) { } return (uint8_t)UART_DATA; }
static void update(void) {
    img_hdr_t h; uint8_t *p = (uint8_t *)&h;
    puts_("update: ready\n");
    for (unsigned i = 0; i < sizeof h; i++) p[i] = rx();
    if (h.magic != IMG_MAGIC || h.length > SLOT_SIZE - VT_OFFSET) { puts_("update: bad header\n"); return; }
    ((volatile img_hdr_t *)SLOT_OTHER)->magic = 0;          /* invalidate the slot BEFORE writing it */
    uint8_t *dst = (uint8_t *)(SLOT_OTHER + VT_OFFSET);
    for (uint32_t i = 0; i < h.length; i++) dst[i] = rx();
    uint32_t c = crc32(dst, h.length);
    if (c != h.crc) { puts_("update: CRC mismatch, image rejected\n"); return; }
    volatile uint32_t *hd = (volatile uint32_t *)SLOT_OTHER; /* header last: commit point */
    hd[1] = h.version; hd[2] = h.length; hd[3] = h.crc; hd[0] = h.magic;
    puts_("update: v"); putdec(h.version); puts_(" written and verified, resetting\n");
    SCB_AIRCR = 0x05FA0004;                                  /* VECTKEY | SYSRESETREQ */
    for (;;) { }
}

/* ---- the node ---- */
static volatile uint32_t ticks;
void SysTick_Handler(void) { ticks++; }

int main(void) {
    UART_BAUD = 16; UART_CTRL = 3;
    puts_("app v"); putdec(VERSION); puts_(" running from slot "); puts_(SLOT_SELF == SLOT_A ? "A\n" : "B\n");
    SYST_RVR = 2500000 - 1; SYST_CVR = 0; SYST_CSR = 7;      /* 100 ms at the 25 MHz system clock */
    uint32_t last_busy = 0;
    for (uint32_t seen = 0;;) {
        while (ticks == seen) __asm volatile ("wfi");        /* sleep until the next tick */
        seen = ticks;
        uint32_t woke = SYST_CVR;                            /* counts down from 2,499,999 */
        int16_t raw;
        int ok = read_temp(&raw);
        puts_("v"); putdec(VERSION); puts_(" t="); putdec(seen * 100); puts_(" ms ");
        if (ok) { puts_("temp="); putdec(raw >> 8); puts_("."); putdec((raw & 0xFF) * 10 / 256); puts_(" C"); }
        else puts_("sensor: no ACK");
        puts_("  previous wake "); putdec(last_busy); puts_(" cycles\n");
        if (UART_STATE & 2) { if ((char)UART_DATA == 'u') { update(); seen = ticks; continue; } }
        last_busy = woke - SYST_CVR;                         /* cycles awake: sensor, print, checks */
    }
}

/* ---- start-up and vector table ---- */
extern uint32_t __data_start, __data_end, __data_load, __bss_start, __bss_end, __stack_top;
void Reset_Handler(void) {
    uint32_t *s = &__data_load, *d = &__data_start;
    while (d < &__data_end) *d++ = *s++;
    for (d = &__bss_start; d < &__bss_end; ) *d++ = 0;
    main();
}
void Default_Handler(void) { for (;;) { } }
__attribute__((section(".isr_vector"), used))
void (* const vectors[16])(void) = { (void (*)(void))&__stack_top, Reset_Handler,
    Default_Handler, Default_Handler, Default_Handler, Default_Handler, Default_Handler,
    0, 0, 0, 0, Default_Handler, Default_Handler, 0, Default_Handler, SysTick_Handler };
