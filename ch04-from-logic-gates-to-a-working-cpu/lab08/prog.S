# prog.S - first program for the single-cycle core: sum 1..10, then print "sum=55\n".
        .equ EXIT,    0x10000000
        .equ CONSOLE, 0x10000004
        .section .text.start
        .globl _start
_start:
        li    t0, 0              # sum
        li    t1, 1              # i
        li    t2, 11
loop:   add   t0, t0, t1
        addi  t1, t1, 1
        bne   t1, t2, loop       # 10 iterations

        la    a0, buffer         # store the result in RAM and load it back
        sw    t0, 0(a0)
        lw    s0, 0(a0)

        li    a1, CONSOLE
        la    a2, msg
print:  lbu   a3, 0(a2)          # print "sum="
        beqz  a3, digits
        sb    a3, 0(a1)
        addi  a2, a2, 1
        j     print
digits: li    a4, 10             # two decimal digits; RV32I has no divide, so subtract
        li    a5, 0
tens:   blt   s0, a4, ones
        sub   s0, s0, a4
        addi  a5, a5, 1
        j     tens
ones:   addi  a5, a5, '0'
        sb    a5, 0(a1)
        addi  s0, s0, '0'
        sb    s0, 0(a1)
        li    a3, '\n'
        sb    a3, 0(a1)

        li    a1, EXIT           # exit code 0: write (0 << 1) | 1
        li    a0, 1
        sw    a0, 0(a1)
1:      j     1b

        .data
msg:    .asciz "sum="
        .align 2
buffer: .word 0
