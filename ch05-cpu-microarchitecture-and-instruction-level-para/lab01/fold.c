/* fold.c - the same chain with an immediate operand. One cycle per add... or not? */
#include "bench.h"
#define ITERS 10000
static volatile uint64_t three = 3;

static void add_reg(void *a) { (void)a; uint64_t x = 0, y = three;
    for (int i = 0; i < ITERS; i++) __asm__ volatile(".rept 1000\n\tadd %1, %0\n\t.endr" : "+r"(x) : "r"(y)); }
static void add_imm(void *a) { (void)a; uint64_t x = 0;
    for (int i = 0; i < ITERS; i++) __asm__ volatile(".rept 1000\n\tadd $3, %0\n\t.endr" : "+r"(x)); }
static void lea_imm(void *a) { (void)a; uint64_t x = 0;
    for (int i = 0; i < ITERS; i++) __asm__ volatile(".rept 1000\n\tlea 3(%0), %0\n\t.endr" : "+r"(x)); }
static void imul_reg(void *a) { (void)a; uint64_t x = 1;
    for (int i = 0; i < ITERS; i++) __asm__ volatile(".rept 1000\n\timul %0, %0\n\t.endr" : "+r"(x)); }

int main(void)
{
    double tpn = tsc_per_ns();
    double cyc_per_ns;                       /* calibrate with the register-add chain */
    uint64_t t = measure(add_reg, NULL, 31, NULL);
    cyc_per_ns = 1e7 / (t / tpn);
    struct { const char *name; void (*fn)(void *); } k[] = {
        { "add  reg, reg", add_reg }, { "add  $3, reg", add_imm },
        { "lea  3(reg), reg", lea_imm }, { "imul reg, reg", imul_reg } };
    for (int i = 0; i < 4; i++) {
        uint64_t best = measure(k[i].fn, NULL, 31, NULL);
        printf("%-18s %.3f cycles per instruction\n", k[i].name, best / tpn * cyc_per_ns / 1e7);
    }
    return 0;
}
