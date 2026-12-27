/* main.c - bare-metal "hello" that also reports what CPU it's running on.
 * Build: riscv64-unknown-elf-gcc -march=rv64imac_zicsr -mabi=lp64 -mcmodel=medany \
 *          -ffreestanding -nostdlib -O2 -Wl,--no-warn-rwx-segments -T link.ld \
 *          -o hello.elf start.S main.c
 * Run:   qemu-system-riscv64 -M virt -bios none -nographic -kernel hello.elf
 */
#include <stdint.h>
#include "uart.h"

static inline uint64_t read_misa(void)
{
    uint64_t v;
    __asm__ volatile("csrr %0, misa" : "=r"(v));
    return v;
}

int main(void)
{
    uart_puts("Hello from bare-metal RISC-V!\n");

    uint64_t misa = read_misa();
    uart_puts("misa = ");
    uart_hex(misa);
    uart_puts("\nbase ISA: RV");
    uart_dec(misa >> 62 == 2 ? 64 : misa >> 62 == 1 ? 32 : 128);
    uart_puts("\nextensions: ");
    for (int i = 0; i < 26; i++)            /* bit i set = extension 'A' + i present */
        if (misa & (1ull << i))
            uart_putc((char)('A' + i));
    uart_puts("\n");
    return 0;
}
