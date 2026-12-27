// dot-neon.S - float dot product with AArch64 Advanced SIMD (NEON).
// Build: aarch64-linux-gnu-gcc -c -o dot-neon.o dot-neon.S
// float dot_vec(const float *a, const float *b, size_t n)   x0 = a, x1 = b, x2 = n
        .text
        .globl  dot_vec
dot_vec:
        movi    v0.4s, #0               // v0 = four partial sums, all 0.0
        lsr     x3, x2, #2              // x3 = number of full 4-float chunks
        cbz     x3, 2f
1:      ld1     {v1.4s}, [x0], #16      // load 4 floats from a, then a += 16 bytes
        ld1     {v2.4s}, [x1], #16      // load 4 floats from b
        fmla    v0.4s, v1.4s, v2.4s     // v0 += v1 * v2, lane by lane (fused multiply-add)
        subs    x3, x3, #1
        b.ne    1b
2:      faddp   v0.4s, v0.4s, v0.4s     // pairwise add: 4 lanes -> 2
        faddp   s0, v0.2s               //               2 lanes -> 1, in s0 (the return register)
        ands    x2, x2, #3              // 0-3 leftover elements
        b.eq    4f
3:      ldr     s1, [x0], #4            // scalar tail
        ldr     s2, [x1], #4
        fmadd   s0, s1, s2, s0          // s0 = s1 * s2 + s0
        subs    x2, x2, #1
        b.ne    3b
4:      ret
