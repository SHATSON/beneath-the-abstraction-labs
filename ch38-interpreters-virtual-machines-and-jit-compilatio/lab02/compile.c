/* compile.c - Lab 2: compile Mini's syntax tree to stack bytecode (bc.h).
   One pass over the tree.  Every expression leaves exactly one value on the stack; every statement
   leaves the stack as it found it.  Forward jumps are emitted with a placeholder and patched once the
   target is known. */
#include <stdlib.h>
#include <string.h>
#include "front.h"
#include "bc.h"

static BcFunc *F;
static int line;

static void byte(int b) {
    F->code = realloc(F->code, F->len + 1); F->lines = realloc(F->lines, (F->len + 1) * sizeof(int));
    F->lines[F->len] = line; F->code[F->len++] = (uint8_t)b;
}
static int emit(int op, int32_t arg) {               /* returns the offset of the operand, for patching */
    byte(op);
    if (!bc_has_arg[op]) return -1;
    int at = F->len;
    for (int i = 0; i < 4; i++) byte((uint32_t)arg >> (8 * i) & 0xff);
    return at;
}
static void patch(int at, int32_t target) { memcpy(F->code + at, &target, 4); }

static void expr(Node *n);
static void store(Node *n) { emit(n->kind == N_SETLOCAL ? BC_STOREL : BC_STOREG, n->slot); }

static void expr(Node *n) {
    line = n->line;
    switch (n->kind) {
    case N_NUM:
        if (n->num < INT32_MIN || n->num > INT32_MAX) { fprintf(stderr, "line %d: constant too large\n", n->line); exit(1); }
        emit(BC_CONST, (int32_t)n->num); break;
    case N_LOCAL: emit(BC_LOADL, n->slot); break;
    case N_GLOBAL: emit(BC_LOADG, n->slot); break;
    case N_SETLOCAL: case N_SETGLOBAL: expr(n->a); emit(BC_DUP, 0); store(n); break;   /* an assignment's value is the value assigned */
    case N_BIN: expr(n->a); expr(n->b); emit(BC_ADD + n->op, 0); break;                  /* BinOp and the opcodes are in the same order */
    case N_NEG: expr(n->a); emit(BC_NEG, 0); break;
    case N_NOT: expr(n->a); emit(BC_NOT, 0); break;
    case N_AND: case N_OR: {
        /* a && b:  a; JUMPF F; b; JUMPF F; CONST 1; JUMP E; F: CONST 0; E:
           a || b:  a; JUMPF R; CONST 1; JUMP E; R: b; NOT; NOT; E:              (NOT NOT turns b into 0 or 1) */
        expr(n->a);
        if (n->kind == N_AND) {
            int f1 = emit(BC_JUMPF, 0); expr(n->b); int f2 = emit(BC_JUMPF, 0);
            emit(BC_CONST, 1); int e = emit(BC_JUMP, 0);
            patch(f1, F->len); patch(f2, F->len); emit(BC_CONST, 0); patch(e, F->len);
        } else {
            int r = emit(BC_JUMPF, 0); emit(BC_CONST, 1); int e = emit(BC_JUMP, 0);
            patch(r, F->len); expr(n->b); emit(BC_NOT, 0); emit(BC_NOT, 0); patch(e, F->len);
        }
        break;
    }
    case N_CALL:
        for (int i = 0; i < n->nkids; i++) expr(n->kids[i]);
        emit(BC_CALL, n->slot); break;
    default: fprintf(stderr, "compile: not an expression\n"); exit(1);
    }
}

static void stmt(Node *n) {
    line = n->line;
    switch (n->kind) {
    case N_BLOCK: for (int i = 0; i < n->nkids; i++) stmt(n->kids[i]); break;
    case N_EXPR:
        if (n->a->kind == N_SETLOCAL || n->a->kind == N_SETGLOBAL) { expr(n->a->a); store(n->a); }   /* no DUP + POP */
        else { expr(n->a); emit(BC_POP, 0); }
        break;
    case N_PRINT: expr(n->a); emit(BC_PRINT, 0); break;
    case N_RETURN: expr(n->a); emit(BC_RET, 0); break;
    case N_IF: {
        expr(n->a); int jf = emit(BC_JUMPF, 0);
        stmt(n->b);
        if (n->c) { int je = emit(BC_JUMP, 0); patch(jf, F->len); stmt(n->c); patch(je, F->len); }
        else patch(jf, F->len);
        break;
    }
    case N_WHILE: {
        int top = F->len;
        expr(n->a); int jf = emit(BC_JUMPF, 0);
        stmt(n->b); emit(BC_JUMP, top);
        patch(jf, F->len);
        break;
    }
    default: fprintf(stderr, "compile: not a statement\n"); exit(1);
    }
}

BcProgram *compile_stack(Program *p) {
    BcProgram *bp = calloc(1, sizeof *bp);
    bp->nfuncs = p->nfuncs; bp->nglobals = p->nglobals;
    bp->funcs = calloc(p->nfuncs, sizeof *bp->funcs);
    for (int i = 0; i < p->nfuncs; i++) {
        Func *f = p->funcs[i];
        F = &bp->funcs[i];
        F->name = strdup(f->name); F->nparams = f->nparams; F->nlocals = f->nlocals;
        stmt(f->body);
        if (i == 0) emit(BC_HALT, 0);
        else { emit(BC_CONST, 0); emit(BC_RET, 0); }   /* falling off the end returns 0 */
    }
    return bp;
}
