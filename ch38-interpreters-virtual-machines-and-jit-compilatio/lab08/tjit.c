/* tjit.c - Lab 8: a template JIT for straight-line Mini functions of one parameter.
       tjit prog.mini N
   Compiles the function f to stack bytecode (Lab 2), then translates each bytecode instruction into a
   fixed sequence of x86-64 instructions that keeps Mini's operand stack on the machine stack.  Sums
   f(i) for i = 0 .. N-1, five times, with a bytecode interpreter and with the machine code, and writes
   the machine code to f.bin for objdump.  Keep N below about 2,000,000: x*x*x must fit in 64 bits. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include "../mini/front.h"
#include "../mini/bc.h"

static uint8_t buf[4096]; static int n;
static void b(int x) { buf[n++] = (uint8_t)x; }
static void bytes(const char *s, int len) { memcpy(buf + n, s, len); n += len; }

static int translate(BcFunc *fn) {
    for (int pc = 0; pc < fn->len; pc += 1 + 4 * bc_has_arg[fn->code[pc]]) {
        int op = fn->code[pc]; int32_t x = bc_has_arg[op] ? bc_arg(fn->code + pc + 1) : 0;
        switch (op) {
        case BC_CONST: b(0x68); memcpy(buf + n, &x, 4); n += 4; break;           /* push imm32 (sign-extended) */
        case BC_LOADL: if (x != 0) return 0; b(0x57); break;                     /* push rdi: the parameter */
        case BC_ADD: bytes("\x59\x58\x48\x01\xc8\x50", 6); break;                /* pop rcx; pop rax; add rax, rcx; push rax */
        case BC_SUB: bytes("\x59\x58\x48\x29\xc8\x50", 6); break;                /* pop rcx; pop rax; sub rax, rcx; push rax */
        case BC_MUL: bytes("\x59\x58\x48\x0f\xaf\xc1\x50", 7); break;            /* pop rcx; pop rax; imul rax, rcx; push rax */
        case BC_RET: bytes("\x58\xc3", 2); return 1;                            /* pop rax; ret */
        default: fprintf(stderr, "tjit: %s is not supported\n", bc_name[op]); return 0;
        }
    }
    return 0;
}

static int64_t interpret(BcFunc *fn, int64_t arg) {   /* the same subset, interpreted */
    int64_t stack[64], *sp = stack;
    for (const uint8_t *pc = fn->code;;) {
        switch (*pc) {
        case BC_CONST: *sp++ = bc_arg(pc + 1); pc += 5; break;
        case BC_LOADL: *sp++ = arg; pc += 5; break;
        case BC_ADD: sp--; sp[-1] += sp[0]; pc++; break;
        case BC_SUB: sp--; sp[-1] -= sp[0]; pc++; break;
        case BC_MUL: sp--; sp[-1] *= sp[0]; pc++; break;
        case BC_RET: return sp[-1];
        }
    }
}

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: tjit prog.mini N\n"); return 2; }
    long N = atol(argv[2]);
    BcProgram *bp = compile_stack(parse_program(read_file(argv[1]), argv[1]));
    BcFunc *fn = NULL;
    for (int i = 0; i < bp->nfuncs; i++) if (!strcmp(bp->funcs[i].name, "f") && bp->funcs[i].nparams == 1) fn = &bp->funcs[i];
    if (!fn || !translate(fn)) { fprintf(stderr, "tjit: need a straight-line function f(x)\n"); return 1; }
    printf("%d bytes of bytecode became %d bytes of machine code\n", fn->len, n);
    FILE *out = fopen("f.bin", "wb"); fwrite(buf, 1, n, out); fclose(out);

    uint8_t *mem = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    memcpy(mem, buf, n);
    mprotect(mem, 4096, PROT_READ | PROT_EXEC);
    int64_t (*jf)(int64_t) = (int64_t (*)(int64_t))mem;

    /* the sums are unsigned, so that they may wrap around without undefined behaviour */
    double t0 = now(); uint64_t s1 = 0;
    for (int r = 0; r < 5; r++) for (long i = 0; i < N; i++) s1 += (uint64_t)interpret(fn, i);
    double t1 = now(); uint64_t s2 = 0;
    for (int r = 0; r < 5; r++) for (long i = 0; i < N; i++) s2 += (uint64_t)jf(i);
    double t2 = now();
    printf("interpreted: sum %llu in %.0f ms\n", (unsigned long long)s1, (t1 - t0) * 1e3);
    printf("JIT:         sum %llu in %.0f ms\n", (unsigned long long)s2, (t2 - t1) * 1e3);
    return 0;
}
