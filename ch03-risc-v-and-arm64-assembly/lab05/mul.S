# mul.S - 64-bit multiplication using only RV64I (no M extension).
# Build: riscv64-linux-gnu-gcc -c -march=rv64id -mabi=lp64d -o mul.o mul.S
        .text

# unsigned long soft_mul(unsigned long a, unsigned long b)
# Shift-and-add: for every 1 bit in b, add a shifted copy of a.
# Returns the low 64 bits of a * b (the same as the mul instruction).
        .globl  soft_mul
soft_mul:
        li      t0, 0           # t0 = product
1:      beqz    a1, 3f          # no bits left in b: done
        andi    t1, a1, 1       # lowest bit of b
        beqz    t1, 2f
        add     t0, t0, a0      # bit set: product += a
2:      slli    a0, a0, 1       # a <<= 1   (the next bit is worth twice as much)
        srli    a1, a1, 1       # b >>= 1
        j       1b
3:      mv      a0, t0
        ret
