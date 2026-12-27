/* svm.c - Lab 3: a stack virtual machine for Mini's bytecode (bc.h), with switch dispatch.
       svm [--count] prog.mini
   The operand stack and the locals share one array.  A call leaves its arguments where they are:
   they become the first locals of the callee's frame, followed by its other locals, set to 0.
   --count reports the number of instructions executed. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "front.h"
#include "bc.h"

#define STACK_SIZE (1 << 20)
#define MAX_FRAMES 10000

typedef struct { BcFunc *fn; const uint8_t *pc; int64_t *base; } Frame;

static void error(BcFunc *fn, const uint8_t *pc, const char *msg) {
    fflush(stdout);
    fprintf(stderr, "line %d: runtime error: %s\n", fn->lines[pc - fn->code], msg);
    exit(1);
}

static long long run(BcProgram *bp) {
    int64_t *stack = calloc(STACK_SIZE, sizeof *stack), *globals = calloc(bp->nglobals + 1, sizeof *globals);
    Frame *frames = malloc(MAX_FRAMES * sizeof *frames); int nframes = 0;
    BcFunc *fn = &bp->funcs[0];
    const uint8_t *pc = fn->code;
    int64_t *base = stack, *sp = stack;               /* sp points one past the top of the stack */
    long long count = 0;
#define ARG bc_arg(pc + 1)
#define BINOP(op) { int64_t b = *--sp; sp[-1] = sp[-1] op b; pc++; break; }
    for (;;) {
        count++;
        switch (*pc) {
        case BC_CONST:  *sp++ = ARG; pc += 5; break;
        case BC_LOADL:  *sp++ = base[bc_arg(pc + 1)]; pc += 5; break;
        case BC_STOREL: base[bc_arg(pc + 1)] = *--sp; pc += 5; break;
        case BC_LOADG:  *sp++ = globals[bc_arg(pc + 1)]; pc += 5; break;
        case BC_STOREG: globals[bc_arg(pc + 1)] = *--sp; pc += 5; break;
        case BC_ADD: BINOP(+)
        case BC_SUB: BINOP(-)
        case BC_MUL: BINOP(*)
        case BC_DIV: if (sp[-1] == 0) error(fn, pc, "division by zero"); BINOP(/)
        case BC_MOD: if (sp[-1] == 0) error(fn, pc, "division by zero"); BINOP(%)
        case BC_LT: BINOP(<)
        case BC_LE: BINOP(<=)
        case BC_GT: BINOP(>)
        case BC_GE: BINOP(>=)
        case BC_EQ: BINOP(==)
        case BC_NE: BINOP(!=)
        case BC_NEG: sp[-1] = -sp[-1]; pc++; break;
        case BC_NOT: sp[-1] = !sp[-1]; pc++; break;
        case BC_JUMP: pc = fn->code + bc_arg(pc + 1); break;
        case BC_JUMPF: if (*--sp == 0) pc = fn->code + bc_arg(pc + 1); else pc += 5; break;
        case BC_CALL: {
            if (nframes == MAX_FRAMES) error(fn, pc, "stack overflow");
            BcFunc *callee = &bp->funcs[bc_arg(pc + 1)];
            frames[nframes++] = (Frame){fn, pc + 5, base};
            base = sp - callee->nparams;
            for (int i = callee->nparams; i < callee->nlocals; i++) *sp++ = 0;
            if (sp + 256 > stack + STACK_SIZE) error(fn, pc, "stack overflow");
            fn = callee; pc = fn->code;
            break;
        }
        case BC_RET: {
            int64_t r = sp[-1];
            sp = base; *sp++ = r;                     /* drop the callee's locals and temporaries */
            Frame *f = &frames[--nframes];
            fn = f->fn; pc = f->pc; base = f->base;
            break;
        }
        case BC_PRINT: printf("%lld\n", (long long)*--sp); pc++; break;
        case BC_POP: sp--; pc++; break;
        case BC_DUP: sp[0] = sp[-1]; sp++; pc++; break;
        case BC_HALT: return count;
        default: error(fn, pc, "bad opcode");
        }
    }
}

int main(int argc, char **argv) {
    const char *path = NULL; int count = 0;
    for (int i = 1; i < argc; i++) { if (!strcmp(argv[i], "--count")) count = 1; else path = argv[i]; }
    if (!path) { fprintf(stderr, "usage: svm [--count] prog.mini\n"); return 2; }
    BcProgram *bp = compile_stack(parse_program(read_file(path), path));
    long long n = run(bp);
    if (count) fprintf(stderr, "instructions executed: %lld\n", n);
    return 0;
}
