# crt0.S - start-up for the FPGA system: stack at the top of the 4 KiB RAM, then main.
        .section .text.start
        .globl _start
_start:
        li    sp, 0x80001000
        call  main
1:      j     1b
