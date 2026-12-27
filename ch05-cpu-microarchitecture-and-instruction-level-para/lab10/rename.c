/* rename.c - register renaming at work, and where it can't help. */
#include "bench.h"

#define R100(s) ".rept 100\n\t" s "\n\t.endr"
#define ITERS 10000                                   /* x 100 = 1M repetitions */
static volatile uint64_t seven = 7;

/* 1. A true dependency: each imul needs the previous result (3-cycle latency). */
static void imul_chain(void *a) { (void)a; uint64_t x = 1, y = seven;
    for (int i = 0; i < ITERS; i++) __asm__ volatile(R100("imul %1, %0") : "+r"(x) : "r"(y)); }

/* 2. Same register name, no real dependency: "mov y, x" overwrites x first, so each imul
 *    starts fresh. Without renaming, reusing x would serialize everything (a WAW hazard). */
static void imul_reuse(void *a) { (void)a; uint64_t x = 1, y = seven;
    for (int i = 0; i < ITERS; i++) __asm__ volatile(R100("mov %1, %0\n\timul %1, %0") : "+r"(x) : "r"(y)); }

/* 3. Move elimination: a chain of register-to-register moves. */
static void mov_chain(void *a) { (void)a; uint64_t x = 1, z = 2;
    for (int i = 0; i < ITERS; i++) __asm__ volatile(R100("mov %0, %1\n\tmov %1, %0") : "+r"(x), "+r"(z)); }

/* 4. cvtsi2sd writes only the low 64 bits of its xmm destination and keeps the rest, so it
 *    must wait for whatever last wrote that register: a false dependency. */
static void cvt_false(void *a) { (void)a; uint64_t n = seven; double d = 0;
    for (int i = 0; i < ITERS; i++)
        __asm__ volatile(R100("cvtsi2sd %1, %0\n\tvaddsd %0, %0, %0") : "+x"(d) : "r"(n)); }

/* 5. The fix compilers use: zero the register first. vxorps of a register with itself is
 *    recognized at rename as "result is zero", which depends on nothing. */
static void cvt_fixed(void *a) { (void)a; uint64_t n = seven; double d = 0;
    for (int i = 0; i < ITERS; i++)
        __asm__ volatile(R100("vxorps %0, %0, %0\n\tcvtsi2sd %1, %0\n\tvaddsd %0, %0, %0") : "+x"(d) : "r"(n)); }

int main(void)
{
    double tpc = 1.0 / cycles_per_tick();
    struct { const char *name; void (*fn)(void *); } k[] = {
        { "imul chain (true dependency)",       imul_chain },
        { "mov + imul, same register name",     imul_reuse },
        { "mov chain (2 moves per step)",       mov_chain  },
        { "cvtsi2sd + vaddsd",                  cvt_false  },
        { "vxorps + cvtsi2sd + vaddsd",         cvt_fixed  },
    };
    printf("%-34s %s\n", "kernel", "cycles per repetition");
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++)
        printf("%-34s %.2f\n", k[i].name, measure(k[i].fn, NULL, 21, NULL) / tpc / (ITERS * 100.0));
    return 0;
}
