/* vm.c - a tiny bytecode interpreter: branchy code whose hot paths only a profile reveals. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum op { PUSH, LOAD, STORE, ADD, SUB, MUL, DIV, MOD, NEG, DECV, JNZV, PRINT, NOP, HALT };

static long run(const int *code, long *vars)
{
    long stack[64], *sp = stack;
    for (int pc = 0;;) {
        switch (code[pc++]) {
        case PUSH:  *sp++ = code[pc++]; break;
        case LOAD:  *sp++ = vars[code[pc++]]; break;
        case STORE: vars[code[pc++]] = *--sp; break;
        case ADD:   sp--; sp[-1] += sp[0]; break;
        case SUB:   sp--; sp[-1] -= sp[0]; break;
        case MUL:   sp--; sp[-1] *= sp[0]; break;
        case DIV:   sp--; if (!sp[0]) { fputs("division by zero\n", stderr); exit(1); } sp[-1] /= sp[0]; break;
        case MOD:   sp--; if (!sp[0]) { fputs("division by zero\n", stderr); exit(1); } sp[-1] %= sp[0]; break;
        case NEG:   sp[-1] = -sp[-1]; break;
        case DECV:  vars[code[pc++]]--; break;
        case JNZV:  if (vars[code[pc]]) pc = code[pc + 1]; else pc += 2; break;
        case PRINT: printf("%ld\n", sp[-1]); break;
        case NOP:   break;
        case HALT:  return sp[-1];
        default:    fprintf(stderr, "bad opcode %d at %d\n", code[pc - 1], pc - 1); exit(1);
        }
    }
}

int main(int argc, char **argv)
{
    long n = argc > 1 ? atol(argv[1]) : 50000000;
    /* acc = 0; do { acc = (acc * 31 + i) % 1000003; } while (--i);   vars: 0 = acc, 1 = i */
    static const int prog[] = {
        PUSH, 0, STORE, 0,                                     /*  0: acc = 0     */
        LOAD, 0, PUSH, 31, MUL, LOAD, 1, ADD,                  /*  4: acc*31 + i  */
        PUSH, 1000003, MOD, STORE, 0,                          /* 12: acc = ... % */
        DECV, 1, JNZV, 1, 4,                                   /* 17: --i, loop   */
        LOAD, 0, HALT                                          /* 22: result      */
    };
    long vars[2] = {0, n};
    struct timespec a, b;
    clock_gettime(CLOCK_MONOTONIC, &a);
    long r = run(prog, vars);
    clock_gettime(CLOCK_MONOTONIC, &b);

    long check = 0;                                            /* the same thing in C */
    for (long i = n; i; i--) check = (check * 31 + i) % 1000003;
    printf("result %ld (C says %ld)  %.1f ms\n", r, check,
           (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6);
    return 0;
}
