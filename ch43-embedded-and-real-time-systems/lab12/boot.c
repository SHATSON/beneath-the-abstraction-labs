/* boot.c - a two-slot bootloader: boot the valid image with the highest version. */
#include "common.h"

static int valid(uint32_t slot) {
    const img_hdr_t *h = (const img_hdr_t *)slot;
    if (h->magic != IMG_MAGIC || h->length == 0 || h->length > SLOT_SIZE - VT_OFFSET) return 0;
    if (crc32((const uint8_t *)(slot + VT_OFFSET), h->length) != h->crc) return 0;
    uint32_t reset = ((const uint32_t *)(slot + VT_OFFSET))[1];
    return reset > slot && reset < slot + SLOT_SIZE;      /* entry point inside the slot */
}

static void report(const char *name, uint32_t slot, int ok) {
    puts_("boot: slot "); puts_(name);
    if (ok) { puts_(" v"); putdec(((const img_hdr_t *)slot)->version); puts_(" valid\n"); }
    else puts_(" invalid\n");
}

void boot_main(void) {
    UART_BAUD = 16; UART_CTRL = 3;
    int a = valid(SLOT_A), b = valid(SLOT_B);
    report("A", SLOT_A, a); report("B", SLOT_B, b);
    uint32_t slot;
    if (a && b) slot = ((img_hdr_t *)SLOT_B)->version > ((img_hdr_t *)SLOT_A)->version ? SLOT_B : SLOT_A;
    else if (b) slot = SLOT_B;
    else if (a) slot = SLOT_A;
    else { puts_("boot: no valid image\n"); for (;;) { } }
    puts_(slot == SLOT_A ? "boot: starting A\n" : "boot: starting B\n");
    const uint32_t *vt = (const uint32_t *)(slot + VT_OFFSET);
    SCB_VTOR = (uint32_t)vt;                               /* the application's vector table */
    __asm volatile ("msr msp, %0\n bx %1" :: "r"(vt[0]), "r"(vt[1]));   /* its stack, its reset */
}

extern uint32_t __stack_top;
__attribute__((section(".isr_vector"), used))
void (* const vectors[2])(void) = { (void (*)(void))&__stack_top, boot_main };
