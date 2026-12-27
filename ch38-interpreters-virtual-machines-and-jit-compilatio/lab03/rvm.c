/* rvm.c - Lab 3: a register virtual machine for Mini, with its own compiler from the syntax tree.
       rvm [--count] [--dis] prog.mini
   An instruction is one 32-bit word: op(8) A(8) B(8) C(8), or op(8) A(8) Bx(16) for the opcodes with a
   16-bit operand.  Each call gets a window of registers R[0..255]: the function's locals come first
   (parameters in R[0], R[1], ...), and temporaries are allocated above them like a stack.
   Arithmetic reads two registers and writes a third, so a local used as an operand costs nothing. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "front.h"

#define ROPS(X) \
    X(LOADI)   /* A sBx: R[A] = sBx (a 16-bit signed constant)       */ \
    X(LOADK)   /* A:     R[A] = the 32-bit word that follows          */ \
    X(MOVE)    /* A B:   R[A] = R[B]                                  */ \
    X(GETG)    /* A Bx:  R[A] = globals[Bx]                           */ \
    X(SETG)    /* A Bx:  globals[Bx] = R[A]                           */ \
    X(ADD) X(SUB) X(MUL) X(DIV) X(MOD)   /* A B C: R[A] = R[B] op R[C] */ \
    X(LT) X(LE) X(GT) X(GE) X(EQ) X(NE) \
    X(ADDI)    /* A B sC: R[A] = R[B] + sC (an 8-bit signed constant) */ \
    X(NEG) X(NOT)   /* A B: R[A] = op R[B]                           */ \
    X(JMP)     /* Bx:    continue at word Bx                          */ \
    X(JMPF)    /* A Bx:  if R[A] == 0, continue at word Bx            */ \
    X(CALL)    /* A Bx:  call function Bx with arguments in R[A], R[A+1], ...; result in R[A] */ \
    X(RET)     /* A:     return R[A]                                  */ \
    X(PRINT)   /* A:     print R[A]                                   */ \
    X(HALT)

enum {
#define X(n) R_##n,
    ROPS(X)
#undef X
};
static const char *rname[] = {
#define X(n) #n,
    ROPS(X)
#undef X
};

#define MK(op, a, b, c) ((uint32_t)(op) | (uint32_t)(a) << 8 | (uint32_t)(b) << 16 | (uint32_t)(c) << 24)
#define MKX(op, a, bx) ((uint32_t)(op) | (uint32_t)(a) << 8 | (uint32_t)((bx) & 0xffff) << 16)
#define OP(i) ((i) & 0xff)
#define RA(i) ((i) >> 8 & 0xff)
#define RB(i) ((i) >> 16 & 0xff)
#define RC(i) ((i) >> 24)
#define BX(i) ((i) >> 16)
#define SBX(i) ((int16_t)((i) >> 16))
#define SC(i) ((int8_t)((i) >> 24))

typedef struct RFunc { const char *name; int nparams, nregs; uint32_t *code; int len; int *lines; } RFunc;

/* ---------- the compiler ---------- */
static RFunc *F; static int freereg, line;

static int emit(uint32_t ins) {
    F->code = realloc(F->code, (F->len + 1) * sizeof *F->code); F->lines = realloc(F->lines, (F->len + 1) * sizeof(int));
    F->lines[F->len] = line; F->code[F->len] = ins; return F->len++;
}
static int newreg(void) {
    if (freereg >= 255) { fprintf(stderr, "line %d: expression too complex for 255 registers\n", line); exit(1); }
    if (freereg + 1 > F->nregs) F->nregs = freereg + 1;
    return freereg++;
}
static void patch(int at, int target) { F->code[at] = (F->code[at] & 0xffff) | (uint32_t)target << 16; }

static void expr_to(Node *n, int dst);
static int expr_any(Node *n) {                        /* the register holding n's value: a local's own, or a new temporary */
    if (n->kind == N_LOCAL) return n->slot;
    int r = newreg(); expr_to(n, r); return r;
}
static void expr_to(Node *n, int dst) {               /* compute n into register dst */
    int save = freereg;
    line = n->line;
    switch (n->kind) {
    case N_NUM:
        if (n->num >= -32768 && n->num <= 32767) emit(MKX(R_LOADI, dst, (int)n->num));
        else { emit(MK(R_LOADK, dst, 0, 0)); emit((uint32_t)(int32_t)n->num); }
        break;
    case N_LOCAL: if (n->slot != dst) emit(MK(R_MOVE, dst, n->slot, 0)); break;
    case N_GLOBAL: emit(MKX(R_GETG, dst, n->slot)); break;
    case N_SETLOCAL: expr_to(n->a, n->slot); if (dst != n->slot) emit(MK(R_MOVE, dst, n->slot, 0)); break;
    case N_SETGLOBAL: { int r = expr_any(n->a); emit(MKX(R_SETG, r, n->slot)); if (r != dst) emit(MK(R_MOVE, dst, r, 0)); break; }
    case N_BIN:
        if ((n->op == OP_ADD || n->op == OP_SUB) && n->b->kind == N_NUM && n->b->num >= -127 && n->b->num <= 127) {
            int b = expr_any(n->a);
            emit(MK(R_ADDI, dst, b, (uint8_t)(n->op == OP_ADD ? n->b->num : -n->b->num)));
        } else {
            int b = expr_any(n->a), c = expr_any(n->b);
            emit(MK(R_ADD + n->op, dst, b, c));
        }
        break;
    case N_NEG: emit(MK(R_NEG, dst, expr_any(n->a), 0)); break;
    case N_NOT: emit(MK(R_NOT, dst, expr_any(n->a), 0)); break;
    case N_AND: case N_OR: {
        /* both operands are evaluated into temporaries, so dst is written only at the end */
        int a = expr_any(n->a);
        if (n->kind == N_AND) {
            int j1 = emit(MKX(R_JMPF, a, 0)); int b = expr_any(n->b); int j2 = emit(MKX(R_JMPF, b, 0));
            emit(MKX(R_LOADI, dst, 1)); int je = emit(MKX(R_JMP, 0, 0));
            patch(j1, F->len); patch(j2, F->len); emit(MKX(R_LOADI, dst, 0)); patch(je, F->len);
        } else {
            int j1 = emit(MKX(R_JMPF, a, 0)); emit(MKX(R_LOADI, dst, 1)); int je = emit(MKX(R_JMP, 0, 0));
            patch(j1, F->len); int b = expr_any(n->b); emit(MK(R_NOT, dst, b, 0)); emit(MK(R_NOT, dst, dst, 0)); patch(je, F->len);
        }
        break;
    }
    case N_CALL: {
        int base = freereg;                           /* the arguments go in consecutive registers at the top */
        for (int i = 0; i < n->nkids; i++) expr_to(n->kids[i], newreg());
        if (n->nkids == 0) newreg();                  /* room for the result */
        emit(MKX(R_CALL, base, n->slot));
        if (dst != base) emit(MK(R_MOVE, dst, base, 0));
        break;
    }
    default: fprintf(stderr, "rcompile: not an expression\n"); exit(1);
    }
    freereg = save;
}

static void stmt(Node *n) {
    int save = freereg;
    line = n->line;
    switch (n->kind) {
    case N_BLOCK: for (int i = 0; i < n->nkids; i++) stmt(n->kids[i]); break;
    case N_EXPR:
        if (n->a->kind == N_SETLOCAL) expr_to(n->a->a, n->a->slot);
        else if (n->a->kind == N_SETGLOBAL) emit(MKX(R_SETG, expr_any(n->a->a), n->a->slot));
        else expr_any(n->a);
        break;
    case N_PRINT: emit(MK(R_PRINT, expr_any(n->a), 0, 0)); break;
    case N_RETURN: emit(MK(R_RET, expr_any(n->a), 0, 0)); break;
    case N_IF: {
        int j = emit(MKX(R_JMPF, expr_any(n->a), 0)); freereg = save;
        stmt(n->b);
        if (n->c) { int je = emit(MKX(R_JMP, 0, 0)); patch(j, F->len); stmt(n->c); patch(je, F->len); }
        else patch(j, F->len);
        break;
    }
    case N_WHILE: {
        int top = F->len;
        int j = emit(MKX(R_JMPF, expr_any(n->a), 0)); freereg = save;
        stmt(n->b); emit(MKX(R_JMP, 0, top)); patch(j, F->len);
        break;
    }
    default: fprintf(stderr, "rcompile: not a statement\n"); exit(1);
    }
    freereg = save;
}

static RFunc *compile_reg(Program *p) {
    RFunc *fs = calloc(p->nfuncs, sizeof *fs);
    for (int i = 0; i < p->nfuncs; i++) {
        F = &fs[i]; F->name = p->funcs[i]->name; F->nparams = p->funcs[i]->nparams;
        freereg = F->nregs = p->funcs[i]->nlocals;
        stmt(p->funcs[i]->body);
        if (i == 0) emit(MK(R_HALT, 0, 0, 0));
        else { int r = newreg(); emit(MKX(R_LOADI, r, 0)); emit(MK(R_RET, r, 0, 0)); }
        if (F->len > 65535) { fprintf(stderr, "%s: function too long\n", F->name); exit(1); }
    }
    return fs;
}

static void disassemble(RFunc *fs, int n) {
    for (int i = 0; i < n; i++) {
        printf("function %d %s: %d params, %d registers, %d words\n", i, fs[i].name, fs[i].nparams, fs[i].nregs, fs[i].len);
        for (int pc = 0; pc < fs[i].len; pc++) {
            uint32_t in = fs[i].code[pc]; int op = OP(in);
            printf("  %4d  %-6s", pc, rname[op]);
            switch (op) {
            case R_LOADI: printf(" r%d %d", RA(in), SBX(in)); break;
            case R_LOADK: printf(" r%d %d", RA(in), (int32_t)fs[i].code[++pc]); break;
            case R_GETG: case R_SETG: printf(" r%d g%d", RA(in), BX(in)); break;
            case R_JMP: printf(" %d", BX(in)); break;
            case R_JMPF: printf(" r%d %d", RA(in), BX(in)); break;
            case R_CALL: printf(" r%d %s", RA(in), fs[BX(in)].name); break;
            case R_ADDI: printf(" r%d r%d %d", RA(in), RB(in), SC(in)); break;
            case R_MOVE: case R_NEG: case R_NOT: printf(" r%d r%d", RA(in), RB(in)); break;
            case R_RET: case R_PRINT: printf(" r%d", RA(in)); break;
            case R_HALT: break;
            default: printf(" r%d r%d r%d", RA(in), RB(in), RC(in));
            }
            putchar('\n');
        }
    }
}

/* ---------- the VM ---------- */
#define NREGS (1 << 20)
typedef struct { RFunc *fn; const uint32_t *pc; int64_t *R; } RFrame;

static void error(RFunc *fn, const uint32_t *pc, const char *msg) {
    fflush(stdout); fprintf(stderr, "line %d: runtime error: %s\n", fn->lines[pc - fn->code], msg); exit(1);
}

static long long run(RFunc *fs, int nglobals) {
    int64_t *regs = calloc(NREGS, sizeof *regs), *globals = calloc(nglobals + 1, sizeof *globals);
    RFrame *frames = malloc(10000 * sizeof *frames); int nframes = 0;
    RFunc *fn = &fs[0];
    const uint32_t *pc = fn->code;
    int64_t *R = regs;
    long long count = 0;
#define BIN(op) R[RA(in)] = R[RB(in)] op R[RC(in)]; break;
    for (;;) {
        uint32_t in = *pc++;
        count++;
        switch (OP(in)) {
        case R_LOADI: R[RA(in)] = SBX(in); break;
        case R_LOADK: R[RA(in)] = (int32_t)*pc++; break;
        case R_MOVE: R[RA(in)] = R[RB(in)]; break;
        case R_GETG: R[RA(in)] = globals[BX(in)]; break;
        case R_SETG: globals[BX(in)] = R[RA(in)]; break;
        case R_ADD: BIN(+)
        case R_SUB: BIN(-)
        case R_MUL: BIN(*)
        case R_DIV: if (R[RC(in)] == 0) error(fn, pc - 1, "division by zero"); BIN(/)
        case R_MOD: if (R[RC(in)] == 0) error(fn, pc - 1, "division by zero"); BIN(%)
        case R_LT: BIN(<)
        case R_LE: BIN(<=)
        case R_GT: BIN(>)
        case R_GE: BIN(>=)
        case R_EQ: BIN(==)
        case R_NE: BIN(!=)
        case R_ADDI: R[RA(in)] = R[RB(in)] + SC(in); break;
        case R_NEG: R[RA(in)] = -R[RB(in)]; break;
        case R_NOT: R[RA(in)] = !R[RB(in)]; break;
        case R_JMP: pc = fn->code + BX(in); break;
        case R_JMPF: if (R[RA(in)] == 0) pc = fn->code + BX(in); break;
        case R_CALL: {
            RFunc *callee = &fs[BX(in)];
            if (nframes == 10000 || R + RA(in) + 512 > regs + NREGS) error(fn, pc - 1, "stack overflow");
            frames[nframes++] = (RFrame){fn, pc, R};
            R += RA(in);                              /* the callee's window starts at its first argument */
            for (int i = callee->nparams; i < callee->nregs; i++) R[i] = 0;
            fn = callee; pc = fn->code;
            break;
        }
        case R_RET: {
            int64_t r = R[RA(in)];
            RFrame *f = &frames[--nframes];
            R = f->R; fn = f->fn; pc = f->pc;
            R[RA(pc[-1])] = r;                        /* the CALL that brought us here names the result register */
            break;
        }
        case R_PRINT: printf("%lld\n", (long long)R[RA(in)]); break;
        case R_HALT: return count;
        default: error(fn, pc - 1, "bad opcode");
        }
    }
}

int main(int argc, char **argv) {
    const char *path = NULL; int count = 0, dis = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--count")) count = 1; else if (!strcmp(argv[i], "--dis")) dis = 1; else path = argv[i];
    }
    if (!path) { fprintf(stderr, "usage: rvm [--count] [--dis] prog.mini\n"); return 2; }
    Program *p = parse_program(read_file(path), path);
    RFunc *fs = compile_reg(p);
    if (dis) { disassemble(fs, p->nfuncs); return 0; }
    long long n = run(fs, p->nglobals);
    if (count) fprintf(stderr, "instructions executed: %lld\n", n);
    return 0;
}
