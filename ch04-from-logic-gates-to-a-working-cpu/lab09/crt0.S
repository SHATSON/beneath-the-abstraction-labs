# crt0.S - C runtime start-up for the simulated SoC: stack, zeroed .bss, main(), exit.
        .section .text.start
        .globl _start
_start:
        la    sp, __stack_top
        la    t0, __bss_start
        la    t1, __bss_end
1:      bgeu  t0, t1, 2f           # clear .bss: C requires globals to start at zero
        sw    zero, 0(t0)
        addi  t0, t0, 4
        j     1b
2:      call  main
        slli  a0, a0, 1            # exit code from main: write (code << 1) | 1
        ori   a0, a0, 1
        li    t0, 0x10000000
        sw    a0, 0(t0)
3:      j     3b
