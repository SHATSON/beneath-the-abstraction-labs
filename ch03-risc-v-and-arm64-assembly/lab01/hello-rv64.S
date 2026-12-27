# hello-rv64.S - write(1, msg, len); exit(0) with raw Linux system calls on RISC-V.
# Build: riscv64-linux-gnu-gcc -nostdlib -static -o hello-rv64 hello-rv64.S
# Run:   qemu-riscv64-static ./hello-rv64
        .section .rodata
msg:    .ascii  "Hello from RISC-V!\n"
        .equ    len, . - msg

        .text
        .globl  _start
_start:
        li      a7, 64          # a7 = syscall number: 64 = write
        li      a0, 1           # a0 = arg 1: stdout
        lla     a1, msg         # a1 = arg 2: PC-relative address (lla = "local load address")
        li      a2, len         # a2 = arg 3: length
        ecall                   # trap into the kernel; a0 <- result

        li      a7, 93          # 93 = exit
        li      a0, 0
        ecall
