/* lat.c - measure the latency and throughput of common instructions.
 * Latency: one chain, each instruction needs the previous result.
 * Throughput: eight independent chains interleaved, so the core can overlap them. */
#include "bench.h"

#define R100(s) ".rept 100\n\t" s "\n\t.endr"
#define ITERS 10000                          /* x 100 repetitions = 1M per chain */

/* Integer: one chain in x0, or eight chains in x0..x7. */
#define INT_KERNELS(name, op)                                                          \
static void name##_lat(void *a) { (void)a; uint64_t x0 = 1, y = 1;                     \
    for (int i = 0; i < ITERS; i++) __asm__ volatile(R100(op " %1, %0") : "+r"(x0) : "r"(y)); } \
static void name##_tp(void *a) { (void)a; uint64_t x0=1,x1=1,x2=1,x3=1,x4=1,x5=1,x6=1,x7=1, y = 1; \
    for (int i = 0; i < ITERS; i++) __asm__ volatile(R100(                              \
        op " %8, %0\n\t" op " %8, %1\n\t" op " %8, %2\n\t" op " %8, %3\n\t"             \
        op " %8, %4\n\t" op " %8, %5\n\t" op " %8, %6\n\t" op " %8, %7")                \
        : "+r"(x0),"+r"(x1),"+r"(x2),"+r"(x3),"+r"(x4),"+r"(x5),"+r"(x6),"+r"(x7) : "r"(y)); }

/* Floating point (scalar double in xmm registers). */
#define FP_KERNELS(name, op)                                                           \
static void name##_lat(void *a) { (void)a; double x0 = 1.0, y = 1.0;                   \
    for (int i = 0; i < ITERS; i++) __asm__ volatile(R100(op " %1, %0, %0") : "+x"(x0) : "x"(y)); } \
static void name##_tp(void *a) { (void)a; double x0=1,x1=1,x2=1,x3=1,x4=1,x5=1,x6=1,x7=1, y = 1.0; \
    for (int i = 0; i < ITERS; i++) __asm__ volatile(R100(                              \
        op " %8, %0, %0\n\t" op " %8, %1, %1\n\t" op " %8, %2, %2\n\t" op " %8, %3, %3\n\t" \
        op " %8, %4, %4\n\t" op " %8, %5, %5\n\t" op " %8, %6, %6\n\t" op " %8, %7, %7") \
        : "+x"(x0),"+x"(x1),"+x"(x2),"+x"(x3),"+x"(x4),"+x"(x5),"+x"(x6),"+x"(x7) : "x"(y)); }

INT_KERNELS(add, "add")
INT_KERNELS(imul, "imul")
FP_KERNELS(addsd, "vaddsd")
FP_KERNELS(mulsd, "vmulsd")
FP_KERNELS(fma, "vfmadd231sd")

/* Loads: a pointer that points to itself. Latency = each load's address is the previous
 * load's result. Throughput = eight independent pointers. */
static void *self[8] __attribute__((aligned(64)));
static void load_lat(void *a) { (void)a; void *p = &self[0];
    for (int i = 0; i < ITERS; i++) __asm__ volatile(R100("mov (%0), %0") : "+r"(p)); }
static void load_tp(void *a) { (void)a; void *p0=&self[0],*p1=&self[1],*p2=&self[2],*p3=&self[3],
    *p4=&self[4],*p5=&self[5],*p6=&self[6],*p7=&self[7];
    for (int i = 0; i < ITERS; i++) __asm__ volatile(R100(
        "mov (%0), %0\n\tmov (%1), %1\n\tmov (%2), %2\n\tmov (%3), %3\n\t"
        "mov (%4), %4\n\tmov (%5), %5\n\tmov (%6), %6\n\tmov (%7), %7")
        : "+r"(p0),"+r"(p1),"+r"(p2),"+r"(p3),"+r"(p4),"+r"(p5),"+r"(p6),"+r"(p7)); }

/* 64-bit division: dividend in rdx:rax, quotient back in rax. Dividing by 1 keeps the
 * value constant, so every division does the same work. */
static void div_lat(void *a) { (void)a; uint64_t x = 0x123456789abcdefULL, d = 1;
    for (int i = 0; i < ITERS; i++)
        __asm__ volatile(R100("xor %%edx, %%edx\n\tdiv %1") : "+a"(x) : "r"(d) : "rdx"); }

int main(void)
{
    for (int i = 0; i < 8; i++) self[i] = &self[i];
    double tpc = 1.0 / cycles_per_tick();          /* TSC ticks per core cycle */
    struct { const char *name; void (*lat)(void *); void (*tp)(void *); } k[] = {
        { "add r64, r64",    add_lat,   add_tp   },
        { "imul r64, r64",   imul_lat,  imul_tp  },
        { "div r64",         div_lat,   NULL     },
        { "vaddsd",          addsd_lat, addsd_tp },
        { "vmulsd",          mulsd_lat, mulsd_tp },
        { "vfmadd231sd",     fma_lat,   fma_tp   },
        { "mov r64, [mem]",  load_lat,  load_tp  },
    };
    printf("%-16s %10s %16s\n", "instruction", "latency", "throughput");
    printf("%-16s %10s %16s\n", "", "(cycles)", "(cycles/instr)");
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++) {
        double lat = measure(k[i].lat, NULL, 21, NULL) / tpc / (ITERS * 100.0);
        if (k[i].tp) {
            double tp = measure(k[i].tp, NULL, 21, NULL) / tpc / (ITERS * 800.0);
            printf("%-16s %10.2f %16.2f\n", k[i].name, lat, tp);
        } else {
            printf("%-16s %10.2f %16s\n", k[i].name, lat, "-");
        }
    }
    return 0;
}
