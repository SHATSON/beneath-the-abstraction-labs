// hello-a64.S - write(1, msg, len); exit(0) with raw Linux system calls on AArch64.
// Build: aarch64-linux-gnu-gcc -nostdlib -static -o hello-a64 hello-a64.S
// Run:   qemu-aarch64-static ./hello-a64
        .section .rodata
msg:    .ascii  "Hello from AArch64!\n"
        .equ    len, . - msg

        .text
        .globl  _start
_start:
        mov     x8, #64         // x8 = syscall number: 64 = write
        mov     x0, #1          // x0 = arg 1: stdout
        adr     x1, msg         // x1 = arg 2: PC-relative address of msg
        mov     x2, #len        // x2 = arg 3: length
        svc     #0              // supervisor call: trap into the kernel

        mov     x8, #93         // 93 = exit
        mov     x0, #0
        svc     #0
