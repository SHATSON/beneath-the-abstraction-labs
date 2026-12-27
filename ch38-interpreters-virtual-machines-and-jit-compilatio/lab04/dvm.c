/* dvm.c - Lab 4: the stack VM of Lab 3 with three dispatch techniques, chosen when it is compiled:
       -DDISPATCH=1  switch:          one indirect jump, shared by every instruction
       -DDISPATCH=2  computed goto:   each handler ends with its own "goto *labels[opcode]"
       -DDISPATCH=3  direct threading: the bytecode is first translated into cells holding the handler's
                     address and the operand, so dispatch is "goto *cell->handler"
   The handlers are written once, with macros for what differs.  There is no instruction counter here,
   so that the loop does only the work of the program. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "front.h"
#include "bc.h"

#ifndef DISPATCH
#define DISPATCH 1
#endif

#define STACK_SIZE (1 << 20)
#define MAX_FRAMES 10000

#if DISPATCH == 3
typedef struct Cell { void *h; int32_t arg; int32_t off; } Cell;   /* off: byte offset, for error messages */
typedef const Cell *PC;
#else
typedef const uint8_t *PC;
#endif
typedef struct { BcFunc *fn; PC pc; int64_t *base; PC code; } Frame;

static void error(BcFunc *fn, int off, const char *msg) {
    fflush(stdout); fprintf(stderr, "line %d: runtime error: %s\n", fn->lines[off], msg); exit(1);
}

static void run(BcProgram *bp) {
    int64_t *stack = calloc(STACK_SIZE, sizeof *stack), *globals = calloc(bp->nglobals + 1, sizeof *globals);
    Frame *frames = malloc(MAX_FRAMES * sizeof *frames); int nframes = 0;

#if DISPATCH >= 2
    static void *labels[BC_NOPS] = {
#define X(name, n) [BC_##name] = &&L_##name,
        OPCODES(X)
#undef X
    };
#endif
#if DISPATCH == 3
    /* translate every function into cells; jump operands become cell indexes */
    Cell **cells = calloc(bp->nfuncs, sizeof *cells);
    for (int f = 0; f < bp->nfuncs; f++) {
        BcFunc *fn = &bp->funcs[f];
        int *index = malloc((fn->len + 1) * sizeof(int)), n = 0;
        for (int pc = 0; pc < fn->len; pc += 1 + 4 * bc_has_arg[fn->code[pc]]) index[pc] = n++;
        cells[f] = malloc(n * sizeof(Cell));
        for (int pc = 0, i = 0; pc < fn->len; pc += 1 + 4 * bc_has_arg[fn->code[pc]], i++) {
            int op = fn->code[pc];
            int32_t arg = bc_has_arg[op] ? bc_arg(fn->code + pc + 1) : 0;
            if (op == BC_JUMP || op == BC_JUMPF) arg = index[arg];
            cells[f][i] = (Cell){labels[op], arg, pc};
        }
        free(index);
    }
#define ARG (pc->arg)
#define NEXT_INS(nbytes) (pc++)
#define JUMP_TO(x) (pc = code + (x))
#define OFF (pc->off)
#define START_OF(f) cells[f]
#define DISPATCH_NEXT goto *pc->h
#else
#define ARG bc_arg(pc + 1)
#define NEXT_INS(nbytes) (pc += (nbytes))
#define JUMP_TO(x) (pc = code + (x))
#define OFF ((int)(pc - code))
#define START_OF(f) bp->funcs[f].code
#if DISPATCH == 2
#define DISPATCH_NEXT goto *labels[*pc]
#endif
#endif

#if DISPATCH == 1
#define CASE(name) case BC_##name:
#define NEXT break
#else
#define CASE(name) L_##name:
#define NEXT DISPATCH_NEXT
#endif

    BcFunc *fn = &bp->funcs[0];
    PC code = START_OF(0), pc = code;
    int64_t *base = stack, *sp = stack;
#define BINOP(op) { int64_t b = *--sp; sp[-1] = sp[-1] op b; NEXT_INS(1); NEXT; }

#if DISPATCH == 1
    for (;;) switch (*pc) {
#else
    DISPATCH_NEXT;
    {
#endif
    CASE(CONST)  *sp++ = ARG; NEXT_INS(5); NEXT;
    CASE(LOADL)  *sp++ = base[ARG]; NEXT_INS(5); NEXT;
    CASE(STOREL) base[ARG] = *--sp; NEXT_INS(5); NEXT;
    CASE(LOADG)  *sp++ = globals[ARG]; NEXT_INS(5); NEXT;
    CASE(STOREG) globals[ARG] = *--sp; NEXT_INS(5); NEXT;
    CASE(ADD) BINOP(+)
    CASE(SUB) BINOP(-)
    CASE(MUL) BINOP(*)
    CASE(DIV) if (sp[-1] == 0) error(fn, OFF, "division by zero"); BINOP(/)
    CASE(MOD) if (sp[-1] == 0) error(fn, OFF, "division by zero"); BINOP(%)
    CASE(LT) BINOP(<)
    CASE(LE) BINOP(<=)
    CASE(GT) BINOP(>)
    CASE(GE) BINOP(>=)
    CASE(EQ) BINOP(==)
    CASE(NE) BINOP(!=)
    CASE(NEG) sp[-1] = -sp[-1]; NEXT_INS(1); NEXT;
    CASE(NOT) sp[-1] = !sp[-1]; NEXT_INS(1); NEXT;
    CASE(JUMP) JUMP_TO(ARG); NEXT;
    CASE(JUMPF) if (*--sp == 0) JUMP_TO(ARG); else NEXT_INS(5); NEXT;
    CASE(CALL) {
        if (nframes == MAX_FRAMES) error(fn, OFF, "stack overflow");
        int f = ARG; BcFunc *callee = &bp->funcs[f];
        NEXT_INS(5);
        frames[nframes++] = (Frame){fn, pc, base, code};
        base = sp - callee->nparams;
        for (int i = callee->nparams; i < callee->nlocals; i++) *sp++ = 0;
        if (sp + 256 > stack + STACK_SIZE) error(fn, OFF, "stack overflow");
        fn = callee; code = pc = START_OF(f);
        NEXT;
    }
    CASE(RET) {
        int64_t r = sp[-1];
        sp = base; *sp++ = r;
        Frame *fr = &frames[--nframes];
        fn = fr->fn; pc = fr->pc; base = fr->base; code = fr->code;
        NEXT;
    }
    CASE(PRINT) printf("%lld\n", (long long)*--sp); NEXT_INS(1); NEXT;
    CASE(POP) sp--; NEXT_INS(1); NEXT;
    CASE(DUP) sp[0] = sp[-1]; sp++; NEXT_INS(1); NEXT;
    CASE(HALT) return;
#if DISPATCH == 1
    default: error(fn, OFF, "bad opcode");
#endif
    }
}

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: dvm prog.mini\n"); return 2; }
    run(compile_stack(parse_program(read_file(argv[1]), argv[1])));
    return 0;
}
