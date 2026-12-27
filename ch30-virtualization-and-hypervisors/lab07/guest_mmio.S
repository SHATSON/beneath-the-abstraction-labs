/* guest_mmio.S - exercise the VMM's MMIO device at 0xd0000000 and compare exit costs:
 * 1. check the device's magic number and use its scratch register;
 * 2. read the I/O port 0x510 100,000 times, then the MMIO TIME register 100,000 times;
 *    the VMM times each phase (phase markers are writes to port 0x511).
 * Results are left in registers: RAX = magic, RBX = scratch read back. */
    .code64
    .set DEV, 0xd0000000
    .globl _start
_start:
    mov  $DEV, %rdi
    mov  (%rdi), %eax           /* MAGIC: a 32-bit MMIO read */
    mov  %rax, %r12
    movabs $0x1122334455667788, %rbx
    mov  %rbx, 0x10(%rdi)       /* SCRATCH: a 64-bit MMIO write */
    mov  0x10(%rdi), %rbx       /* ... and read back */

    mov  $1, %al ; mov $0x511, %dx ; out %al, %dx      /* phase 1 begins: port I/O */
    mov  $100000, %ecx
    mov  $0x510, %dx
1:  in   %dx, %al
    dec  %ecx
    jnz  1b
    mov  $2, %al ; mov $0x511, %dx ; out %al, %dx      /* phase 2 begins: MMIO */
    mov  $100000, %ecx
2:  mov  8(%rdi), %rax          /* TIME */
    dec  %ecx
    jnz  2b
    mov  $3, %al ; mov $0x511, %dx ; out %al, %dx      /* done */
    mov  %r12, %rax
    movl $1, 0x18(%rdi)         /* DOORBELL */
    hlt
