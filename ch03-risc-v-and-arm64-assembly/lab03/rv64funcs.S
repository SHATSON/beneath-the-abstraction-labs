# rv64funcs.S - three classic routines in RV64I assembly.
# Build: riscv64-linux-gnu-gcc -c -o rv64funcs.o rv64funcs.S
# Calling convention (RISC-V psABI): arguments a0-a7, result a0,
# return address in ra, callee-saved s0-s11, temporaries t0-t6.
        .text

# long fib(long n): iterative, fib(0) = 0, fib(1) = 1
        .globl  fib
fib:
        li      t0, 0           # t0 = fib(i)
        li      t1, 1           # t1 = fib(i + 1)
        beqz    a0, 2f          # n == 0: answer is 0
1:      add     t2, t0, t1      # t2 = fib(i + 2)
        mv      t0, t1
        mv      t1, t2
        addi    a0, a0, -1
        bnez    a0, 1b          # "1b" = the nearest label 1 backward
2:      mv      a0, t0
        ret                     # pseudo-op for: jalr x0, 0(ra)

# void bubble_sort(long *a, long n): ascending, in place
        .globl  bubble_sort
bubble_sort:
        addi    a1, a1, -1      # a1 = n - 1 = number of passes
        blez    a1, 4f
1:      mv      t0, a0          # t0 = &a[0]
        mv      t1, a1          # t1 = comparisons left in this pass
2:      ld      t2, 0(t0)       # t2 = a[j]
        ld      t3, 8(t0)       # t3 = a[j + 1]
        ble     t2, t3, 3f      # already in order (signed compare)
        sd      t3, 0(t0)       # swap
        sd      t2, 8(t0)
3:      addi    t0, t0, 8
        addi    t1, t1, -1
        bnez    t1, 2b
        addi    a1, a1, -1      # each pass fixes the largest remaining element
        bnez    a1, 1b
4:      ret

# void str_reverse(char *s): reverse a NUL-terminated string in place
        .globl  str_reverse
str_reverse:
        mv      t0, a0          # t0 = end pointer, search for the NUL
1:      lbu     t1, 0(t0)
        beqz    t1, 2f
        addi    t0, t0, 1
        j       1b
2:      addi    t0, t0, -1      # t0 = last character
3:      bgeu    a0, t0, 4f      # stop when the pointers meet (unsigned compare)
        lbu     t1, 0(a0)
        lbu     t2, 0(t0)
        sb      t2, 0(a0)
        sb      t1, 0(t0)
        addi    a0, a0, 1
        addi    t0, t0, -1
        j       3b
4:      ret
