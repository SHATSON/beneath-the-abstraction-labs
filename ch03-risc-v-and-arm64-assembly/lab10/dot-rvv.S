# dot-rvv.S - float dot product with the RISC-V Vector extension (RVV 1.0).
# Build: riscv64-linux-gnu-gcc -march=rv64gcv -c -o dot-rvv.o dot-rvv.S
# float dot_vec(const float *a, const float *b, size_t n)   a0 = a, a1 = b, a2 = n
# Note what is missing: no tail loop. vsetvli handles any n, and the same
# binary runs on CPUs with any vector length.
        .text
        .globl  dot_vec
dot_vec:
        vsetvli t0, zero, e32, m1, ta, ma   # vl = VLMAX: as many 32-bit lanes as the CPU has
        vmv.v.i v8, 0                       # v8 = partial sums, all 0.0
1:      vsetvli t0, a2, e32, m1, tu, ma     # vl = min(n, VLMAX); "tu" keeps lanes past vl intact
        vle32.v v0, (a0)                    # load vl floats from a
        vle32.v v1, (a1)                    # load vl floats from b
        vfmacc.vv v8, v0, v1                # v8 += v0 * v1 (first vl lanes)
        sub     a2, a2, t0                  # n -= vl
        slli    t1, t0, 2                   # bytes consumed = vl * 4
        add     a0, a0, t1
        add     a1, a1, t1
        bnez    a2, 1b
        vsetvli t0, zero, e32, m1, ta, ma   # back to all lanes for the reduction
        vmv.s.x v9, zero                    # v9[0] = 0.0 (the bit pattern of +0.0 is all zeros)
        vfredusum.vs v9, v8, v9             # v9[0] = sum of all lanes of v8
        vfmv.f.s fa0, v9                    # return value in fa0
        ret
