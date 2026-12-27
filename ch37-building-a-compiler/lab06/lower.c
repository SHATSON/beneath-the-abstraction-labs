/* lower.c - Lab 6: lower the checked syntax tree to three-address IR.
   Scalar locals whose address is never taken become virtual registers (assigned many times, until Lab 7
   puts the IR in SSA form); arrays and address-taken locals get stack slots and are accessed with load
   and store.  Control flow becomes explicit basic blocks and branches. */
#include <stdlib.h>
#include <string.h>
#include "ir.h"

static IFunc *F; static Block *cur;
static int *home;                     /* local var id -> its vreg, or -1 if it lives in memory */
static int *slot;                     /* local var id -> its stack-slot offset */

static Block *new_block(void) { Block *b = calloc(1, sizeof *b); b->id = F->nblocks; PUSH(F->blocks, F->nblocks, b); return b; }
static int new_vreg(const char *name) { PUSH(F->vname, F->nvregs, (char *)name); return F->nvregs - 1; }
static Inst *emit(Op op, int dst, int a, int b) {
    Inst *i = calloc(1, sizeof *i); i->op = op; i->dst = dst; i->a = a; i->b = b;
    PUSH(cur->ins, cur->nins, i); return i;
}
static int value(Op op, int a, int b) { int d = new_vreg(NULL); emit(op, d, a, b); return d; }
static int constant(int64_t v) { int d = new_vreg(NULL); emit(I_CONST, d, -1, -1)->imm = v; return d; }
static void jump(Block *to) { emit(I_JMP, -1, -1, -1)->t = to; }
static void branch(int c, Block *t, Block *f) { Inst *i = emit(I_BR, -1, c, -1); i->t = t; i->f = f; }
static int terminated(void) { return cur->nins && is_terminator(cur->ins[cur->nins - 1]->op); }
static void start(Block *b) { if (!terminated()) jump(b); cur = b; }

/* which locals have their address taken (or are arrays)?  Those must live in memory. */
static void find_addressed(Node *n, char *mem) {
    if (!n) return;
    if (n->kind == N_ADDR && n->lhs->kind == N_VAR && !n->lhs->var->is_global) mem[n->lhs->var->id] = 1;
    find_addressed(n->lhs, mem); find_addressed(n->rhs, mem); find_addressed(n->cond, mem);
    find_addressed(n->then, mem); find_addressed(n->els, mem); find_addressed(n->init, mem);
    find_addressed(n->step, mem); find_addressed(n->body, mem);
    for (int i = 0; i < n->nkids; i++) find_addressed(n->kids[i], mem);
}

static int expr(Node *n);
static int elem_size(Type *t) { return t->kind == TY_PTR || t->kind == TY_ARRAY ? t->base->size : 1; }
static int in_memory(Var *v) { return v->is_global || home[v->id] < 0; }

static int addr(Node *n) {            /* a vreg holding the address of an lvalue in memory */
    switch (n->kind) {
    case N_VAR:
        if (n->var->is_global) { int d = new_vreg(NULL); emit(I_GLOBAL, d, -1, -1)->sym = n->var->name; return d; }
        { int d = new_vreg(NULL); emit(I_SLOT, d, -1, -1)->imm = slot[n->var->id]; return d; }
    case N_DEREF: return expr(n->lhs);
    case N_INDEX: {
        int base = expr(n->lhs), ix = expr(n->rhs);
        return value(I_ADD, base, value(I_MUL, ix, constant(n->ty->size)));
    }
    default: fprintf(stderr, "internal error: not an lvalue\n"); exit(2);
    }
}
static int load(Node *n, int a) {      /* the value of an lvalue whose address is in a */
    if (n->ty->kind == TY_ARRAY) return a;                 /* arrays decay to their address */
    int d = new_vreg(NULL); emit(I_LOAD, d, a, -1)->size = n->ty->size; return d;
}

static int expr(Node *n) {
    switch (n->kind) {
    case N_NUM: return constant(n->val);
    case N_STR: { int d = new_vreg(NULL); emit(I_STR, d, -1, -1)->imm = n->str_id; return d; }
    case N_VAR: if (!in_memory(n->var)) return home[n->var->id]; return load(n, addr(n));
    case N_INDEX: case N_DEREF: return load(n, addr(n));
    case N_ADDR: return addr(n->lhs);
    case N_NEG: return value(I_NEG, expr(n->lhs), -1);
    case N_NOT: return value(I_NOT, expr(n->lhs), -1);
    case N_ASSIGN: {
        if (n->lhs->kind == N_VAR && !in_memory(n->lhs->var)) {           /* a register variable */
            int v = expr(n->rhs), h = home[n->lhs->var->id];
            emit(n->lhs->ty->kind == TY_CHAR ? I_SEXT8 : I_COPY, h, v, -1);
            return h;
        }
        int a = addr(n->lhs), v = expr(n->rhs);
        emit(I_STORE, -1, a, v)->size = n->lhs->ty->size;
        return v;
    }
    case N_AND: case N_OR: {          /* r = 0 or 1, through two paths that meet again */
        int r = new_vreg(NULL);
        Block *rhs = new_block(), *done = new_block(), *shortc = new_block();
        int l = expr(n->lhs);
        if (n->kind == N_AND) branch(l, rhs, shortc); else branch(l, shortc, rhs);
        cur = shortc; emit(I_COPY, r, constant(n->kind == N_OR), -1); jump(done);
        cur = rhs; { int v = expr(n->rhs); emit(I_COPY, r, value(I_NE, v, constant(0)), -1); } jump(done);
        cur = done; return r;
    }
    case N_CALL: {
        int *args = malloc(n->nkids * sizeof(int) + 1);
        for (int i = 0; i < n->nkids; i++) args[i] = expr(n->kids[i]);
        int d = n->ty->kind == TY_VOID ? -1 : new_vreg(NULL);
        Inst *c = emit(I_CALL, d, -1, -1); c->sym = n->name; c->args = args; c->nargs = n->nkids;
        if (d >= 0 && n->ty->kind == TY_CHAR) return value(I_SEXT8, d, -1);
        return d;
    }
    case N_BINOP: {
        Type *lt = n->lhs->ty, *rt = n->rhs->ty;
        int a = expr(n->lhs), b = expr(n->rhs);
        switch (n->op) {
        case T_PLUS:
            if (is_pointerish(lt)) b = value(I_MUL, b, constant(elem_size(lt)));
            else if (is_pointerish(rt)) a = value(I_MUL, a, constant(elem_size(rt)));
            return value(I_ADD, a, b);
        case T_MINUS:
            if (is_pointerish(lt) && is_pointerish(rt)) return value(I_DIV, value(I_SUB, a, b), constant(elem_size(lt)));
            if (is_pointerish(lt)) b = value(I_MUL, b, constant(elem_size(lt)));
            return value(I_SUB, a, b);
        case T_STAR: return value(I_MUL, a, b);
        case T_SLASH: return value(I_DIV, a, b);
        case T_PERCENT: return value(I_MOD, a, b);
        case T_EQ: return value(I_EQ, a, b); case T_NE: return value(I_NE, a, b);
        case T_LT: return value(I_LT, a, b); case T_LE: return value(I_LE, a, b);
        case T_GT: return value(I_GT, a, b); default: return value(I_GE, a, b);
        }
    }
    default: fprintf(stderr, "internal error: expression kind %d\n", n->kind); exit(2);
    }
}

static void stmt(Node *n) {
    switch (n->kind) {
    case N_BLOCK: for (int i = 0; i < n->nkids; i++) stmt(n->kids[i]); return;
    case N_DECL:
        if (n->init) {
            int v = expr(n->init);
            if (!in_memory(n->var)) emit(n->var->ty->kind == TY_CHAR ? I_SEXT8 : I_COPY, home[n->var->id], v, -1);
            else { int a = new_vreg(NULL); emit(I_SLOT, a, -1, -1)->imm = slot[n->var->id]; emit(I_STORE, -1, a, v)->size = n->var->ty->size; }
        }
        return;
    case N_EXPR: expr(n->lhs); return;
    case N_RETURN: emit(I_RET, -1, n->lhs ? expr(n->lhs) : -1, -1); cur = new_block(); return;   /* code after a return is unreachable */
    case N_IF: {
        Block *then = new_block(), *els = new_block(), *done = new_block();
        branch(expr(n->cond), then, els);
        cur = then; stmt(n->then); start(done);
        cur = els; if (n->els) stmt(n->els); start(done);
        return;
    }
    case N_WHILE: case N_FOR: {
        if (n->init) expr(n->init);
        Block *head = new_block(), *body = new_block(), *done = new_block();
        start(head);
        if (n->cond) branch(expr(n->cond), body, done); else jump(body);
        cur = body; stmt(n->body); if (n->step) expr(n->step); start(head);
        cur = done; return;
    }
    default: fprintf(stderr, "internal error: statement kind %d\n", n->kind); exit(2);
    }
}

static IFunc *lower_func(Func *fn) {
    F = calloc(1, sizeof *F); F->name = fn->name; F->ast = fn;
    home = malloc(fn->nlocals * sizeof(int)); slot = malloc(fn->nlocals * sizeof(int));
    char *mem = calloc(fn->nlocals, 1); find_addressed(fn->body, mem);
    for (int i = 0; i < fn->nlocals; i++) {
        Var *v = fn->locals[i];
        if (mem[i] || v->ty->kind == TY_ARRAY) {                   /* give it a stack slot, 8-byte aligned */
            home[i] = -1; slot[i] = F->frame; F->frame += (v->ty->size + 7) / 8 * 8;
        } else home[i] = new_vreg(v->name);
    }
    cur = new_block();
    for (int i = 0; i < fn->nparams; i++) {                       /* incoming arguments arrive in fresh vregs */
        Var *v = fn->params[i]; int r = new_vreg(v->name); PUSH(F->params, F->nparams, r);
        if (home[v->id] >= 0) emit(I_COPY, home[v->id], r, -1);
        else { int a = new_vreg(NULL); emit(I_SLOT, a, -1, -1)->imm = slot[v->id]; emit(I_STORE, -1, a, r)->size = v->ty->size; }
    }
    stmt(fn->body);
    if (!terminated()) emit(I_RET, -1, fn->ty->ret->kind == TY_VOID ? -1 : constant(0), -1);
    compute_cfg(F);
    return F;
}

IProgram *lower_program(Program *p) {
    IProgram *ip = calloc(1, sizeof *ip); ip->ast = p;
    for (int i = 0; i < p->nfuncs; i++) if (p->funcs[i]->body) PUSH(ip->funcs, ip->nfuncs, lower_func(p->funcs[i]));
    return ip;
}
