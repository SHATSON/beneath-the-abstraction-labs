/* gen_stack.c - Lab 4: x86-64 code straight from the syntax tree, treating the CPU as a stack machine.
   Every expression leaves its value in %rax; a binary operator evaluates its left operand, pushes it,
   evaluates the right one, pops the left into %rdi, and combines them.  Locals live at fixed negative
   offsets from %rbp.  This version compiles a single function, main, with no calls. */
#include <stdio.h>
#include <stdlib.h>
#include "sema.h"

static FILE *out; static int label;
static Func *cur;
#define emit(...) (fprintf(out, "\t" __VA_ARGS__), fputc('\n', out))

static void expr(Node *n);
static void load(Type *t) {                     /* %rax holds an address; replace it with the value there */
    if (t->kind == TY_ARRAY) return;            /* an array's "value" is its address */
    if (t->size == 1) emit("movsbq (%%rax), %%rax"); else emit("movq (%%rax), %%rax");
}
static void store(Type *t) {                    /* store %rax at the address on top of the stack */
    emit("popq %%rdi");
    if (t->size == 1) emit("movb %%al, (%%rdi)"); else emit("movq %%rax, (%%rdi)");
}
static void addr(Node *n) {                     /* leave the address of an lvalue in %rax */
    switch (n->kind) {
    case N_VAR: emit("leaq %d(%%rbp), %%rax", n->var->offset); return;
    case N_DEREF: expr(n->lhs); return;
    case N_INDEX:                               /* &a[i] = a + i * sizeof(element) */
        expr(n->lhs); emit("pushq %%rax"); expr(n->rhs);
        emit("imulq $%d, %%rax", n->ty->size); emit("popq %%rdi"); emit("addq %%rdi, %%rax"); return;
    default: fprintf(stderr, "internal error: not an lvalue\n"); exit(2);
    }
}
static int elem_size(Type *t) { return t->kind == TY_PTR || t->kind == TY_ARRAY ? t->base->size : 1; }

static void expr(Node *n) {
    switch (n->kind) {
    case N_NUM: emit("movq $%lld, %%rax", (long long)n->val); return;
    case N_VAR: case N_INDEX: case N_DEREF: addr(n); load(n->ty); return;
    case N_ADDR: addr(n->lhs); return;
    case N_NEG: expr(n->lhs); emit("negq %%rax"); return;
    case N_NOT: expr(n->lhs); emit("cmpq $0, %%rax"); emit("sete %%al"); emit("movzbq %%al, %%rax"); return;
    case N_ASSIGN: addr(n->lhs); emit("pushq %%rax"); expr(n->rhs); store(n->lhs->ty); return;
    case N_AND: case N_OR: {                    /* short-circuit: the right side runs only if needed */
        int l = label++;
        expr(n->lhs); emit("cmpq $0, %%rax"); emit("%s .L.sc.%d", n->kind == N_AND ? "je" : "jne", l);
        expr(n->rhs); emit("cmpq $0, %%rax");
        fprintf(out, ".L.sc.%d:\n", l); emit("setne %%al"); emit("movzbq %%al, %%rax"); return;
    }
    case N_BINOP: {
        Type *lt = n->lhs->ty, *rt = n->rhs->ty;
        expr(n->lhs); emit("pushq %%rax"); expr(n->rhs); emit("movq %%rax, %%rdi"); emit("popq %%rax");
        /* now %rax = left, %rdi = right */
        switch (n->op) {
        case T_PLUS:
            if (is_pointerish(lt)) emit("imulq $%d, %%rdi", elem_size(lt));
            else if (is_pointerish(rt)) emit("imulq $%d, %%rax", elem_size(rt));
            emit("addq %%rdi, %%rax"); return;
        case T_MINUS:
            if (is_pointerish(lt) && is_pointerish(rt)) {       /* (p - q) / sizeof(element) */
                emit("subq %%rdi, %%rax"); emit("movq $%d, %%rdi", elem_size(lt)); emit("cqto"); emit("idivq %%rdi"); return;
            }
            if (is_pointerish(lt)) emit("imulq $%d, %%rdi", elem_size(lt));
            emit("subq %%rdi, %%rax"); return;
        case T_STAR: emit("imulq %%rdi, %%rax"); return;
        case T_SLASH: emit("cqto"); emit("idivq %%rdi"); return;
        case T_PERCENT: emit("cqto"); emit("idivq %%rdi"); emit("movq %%rdx, %%rax"); return;
        default: {
            const char *set = n->op == T_EQ ? "sete" : n->op == T_NE ? "setne" : n->op == T_LT ? "setl" :
                              n->op == T_LE ? "setle" : n->op == T_GT ? "setg" : "setge";
            emit("cmpq %%rdi, %%rax"); emit("%s %%al", set); emit("movzbq %%al, %%rax"); return;
        }
        }
    }
    default: fprintf(stderr, "internal error: Lab 4 cannot compile expression kind %d\n", n->kind); exit(2);
    }
}

static void stmt(Node *n) {
    int l;
    switch (n->kind) {
    case N_BLOCK: for (int i = 0; i < n->nkids; i++) stmt(n->kids[i]); return;
    case N_DECL: if (n->init) { emit("leaq %d(%%rbp), %%rax", n->var->offset); emit("pushq %%rax"); expr(n->init); store(n->var->ty); } return;
    case N_EXPR: expr(n->lhs); return;
    case N_RETURN: if (n->lhs) expr(n->lhs); emit("jmp .L.return.%s", cur->name); return;
    case N_IF:
        l = label++; expr(n->cond); emit("cmpq $0, %%rax"); emit("je .L.else.%d", l);
        stmt(n->then); emit("jmp .L.end.%d", l);
        fprintf(out, ".L.else.%d:\n", l); if (n->els) stmt(n->els);
        fprintf(out, ".L.end.%d:\n", l); return;
    case N_WHILE: case N_FOR:
        l = label++;
        if (n->init) expr(n->init);
        fprintf(out, ".L.top.%d:\n", l);
        if (n->cond) { expr(n->cond); emit("cmpq $0, %%rax"); emit("je .L.end.%d", l); }
        stmt(n->body);
        if (n->step) expr(n->step);
        emit("jmp .L.top.%d", l);
        fprintf(out, ".L.end.%d:\n", l); return;
    default: fprintf(stderr, "internal error: statement kind %d\n", n->kind); exit(2);
    }
}

void gen_stack(Program *p, FILE *o) {
    out = o; label = 0;
    for (int i = 0; i < p->nfuncs; i++) {
        Func *f = p->funcs[i]; if (!f->body) continue;
        cur = f;
        int off = 0;                                      /* lay out locals below %rbp, each aligned to 8 */
        for (int j = 0; j < f->nlocals; j++) { off += (f->locals[j]->ty->size + 7) / 8 * 8; f->locals[j]->offset = -off; }
        int frame = (off + 15) / 16 * 16;                 /* keep %rsp 16-byte aligned */
        fprintf(out, "\t.text\n\t.globl %s\n%s:\n", f->name, f->name);
        emit("pushq %%rbp"); emit("movq %%rsp, %%rbp"); emit("subq $%d, %%rsp", frame);
        stmt(f->body);
        emit("movq $0, %%rax");                           /* falling off the end of main returns 0 */
        fprintf(out, ".L.return.%s:\n", f->name);
        emit("movq %%rbp, %%rsp"); emit("popq %%rbp"); emit("ret");
    }
    fprintf(out, "\t.section .note.GNU-stack,\"\",@progbits\n");
}
