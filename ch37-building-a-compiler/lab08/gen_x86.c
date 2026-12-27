/* gen_x86.c - Lab 8: x86-64 code from register-allocated IR.
   Allocatable registers: caller-saved rcx, rsi, rdi, r8, r9; callee-saved rbx, r12-r15.  rax, rdx, r10 and
   r11 are scratch: rax and rdx because idiv, cqto and return values use them, r10 and r11 for operands that
   live in memory.  Instruction selection is local and simple: constants become immediates, and a
   comparison that feeds only the branch right after it becomes cmp + jcc instead of setcc + test. */
#include <stdlib.h>
#include <string.h>
#include "regalloc.h"

static FILE *out; static IFunc *F; static Alloc *A;
static int ncs, frame_bytes;                    /* callee-saved registers pushed; bytes below them */
static const char *rname[] = {"%rcx", "%rsi", "%rdi", "%r8", "%r9", "%rbx", "%r12", "%r13", "%r14", "%r15"};
static const char *argreg[] = {"%rdi", "%rsi", "%rdx", "%rcx", "%r8", "%r9"};
static Target X86 = {5, 5};
#define emit(...) (fprintf(out, "\t" __VA_ARGS__), fputc('\n', out))

static int fits32(int64_t v) { return v >= INT32_MIN && v <= INT32_MAX; }
static char buf[8][48]; static int bufi;
/* where a vreg lives, as an operand: an immediate, a register, or a stack slot */
static const char *loc(int v) {
    char *b = buf[bufi++ % 8];
    if (A->is_const[v] && fits32(A->cval[v])) snprintf(b, 48, "$%lld", (long long)A->cval[v]);
    else if (A->is_const[v]) { emit("movabsq $%lld, %%r11", (long long)A->cval[v]); return "%r11"; }
    else if (A->reg[v] >= 0) return rname[A->reg[v]];
    else if (A->spill[v] >= 0) snprintf(b, 48, "%d(%%rbp)", -8 * ncs - F->frame - 8 * (A->spill[v] + 1));
    else return "%rax";                         /* a value that is never used: write it anywhere */
    return b;
}
static int is_reg(const char *s) { return s[0] == '%'; }
static int is_mem(const char *s) { return s[0] != '%' && s[0] != '$'; }
static void mov(const char *src, const char *dst) {
    if (!strcmp(src, dst)) return;
    if (is_mem(src) && is_mem(dst)) { emit("movq %s, %%rax", src); src = "%rax"; }
    emit("movq %s, %s", src, dst);
}
static const char *in_reg(int v, const char *scratch) {   /* operand in a register (load or materialise if needed) */
    const char *s = loc(v);
    if (is_reg(s)) return s;
    emit("movq %s, %s", s, scratch); return scratch;
}

static const char *cc(Op op) { return op == I_EQ ? "e" : op == I_NE ? "ne" : op == I_LT ? "l" : op == I_LE ? "le" : op == I_GT ? "g" : "ge"; }
static int is_cmp(Op op) { return op >= I_EQ && op <= I_GE; }
static const char *inverse(const char *c) {
    static const char *pairs[][2] = {{"e", "ne"}, {"ne", "e"}, {"l", "ge"}, {"ge", "l"}, {"le", "g"}, {"g", "le"}};
    for (int i = 0; i < 6; i++) if (!strcmp(c, pairs[i][0])) return pairs[i][1];
    return c;
}

static void binop(const char *mn, Inst *in, int commutative) {
    const char *d = loc(in->dst), *a = loc(in->a), *b = loc(in->b);
    if (is_reg(d) && strcmp(d, b)) { mov(a, d); emit("%s %s, %s", mn, b, d); return; }
    if (commutative && is_reg(d) && !strcmp(d, b)) { emit("%s %s, %s", mn, a, d); return; }
    emit("movq %s, %%rax", a); emit("%s %s, %%rax", mn, b); mov("%rax", d);
}
static void compare(Inst *in) {                 /* sets the flags for in->a ? in->b */
    const char *a = loc(in->a), *b = loc(in->b);
    if (!is_reg(a) && !(is_mem(a) && !is_mem(b))) a = in_reg(in->a, "%r10");
    if (is_mem(a) && is_mem(b)) b = in_reg(in->b, "%r11");
    emit("cmpq %s, %s", b, a);
}

static void inst(Block *blk, int j, Block *next) {
    Inst *in = blk->ins[j];
    switch (in->op) {
    case I_CONST: return;                       /* rematerialised at each use */
    case I_COPY: mov(loc(in->a), loc(in->dst)); return;
    case I_ADD: binop("addq", in, 1); return;
    case I_SUB: binop("subq", in, 0); return;
    case I_MUL: binop("imulq", in, 1); return;
    case I_DIV: case I_MOD: {
        emit("movq %s, %%rax", loc(in->a)); emit("cqto");
        const char *b = loc(in->b); if (b[0] == '$') { emit("movq %s, %%r10", b); b = "%r10"; }
        emit("idivq %s", b); mov(in->op == I_DIV ? "%rax" : "%rdx", loc(in->dst)); return;
    }
    case I_EQ: case I_NE: case I_LT: case I_LE: case I_GT: case I_GE: {
        Inst *nx = j + 1 < blk->nins ? blk->ins[j + 1] : NULL;
        if (nx && nx->op == I_BR && nx->a == in->dst && A->uses[in->dst] == 1) return;   /* fused into the branch */
        compare(in); emit("set%s %%al", cc(in->op)); emit("movzbq %%al, %%rax"); mov("%rax", loc(in->dst)); return;
    }
    case I_NEG: emit("movq %s, %%rax", loc(in->a)); emit("negq %%rax"); mov("%rax", loc(in->dst)); return;
    case I_NOT: emit("cmpq $0, %s", in_reg(in->a, "%r10")); emit("sete %%al"); emit("movzbq %%al, %%rax"); mov("%rax", loc(in->dst)); return;
    case I_SEXT8: emit("movq %s, %%rax", loc(in->a)); emit("movsbq %%al, %%rax"); mov("%rax", loc(in->dst)); return;
    case I_SLOT: {
        const char *d = loc(in->dst), *r = is_reg(d) ? d : "%rax";
        emit("leaq %d(%%rbp), %s", (int)in->imm - 8 * ncs - F->frame, r); mov(r, d); return;
    }
    case I_GLOBAL: case I_STR: {
        const char *d = loc(in->dst), *r = is_reg(d) ? d : "%rax";
        if (in->op == I_GLOBAL) emit("leaq %s(%%rip), %s", in->sym, r); else emit("leaq .L.str.%d(%%rip), %s", (int)in->imm, r);
        mov(r, d); return;
    }
    case I_LOAD: {
        const char *p = in_reg(in->a, "%r10"), *d = loc(in->dst), *r = is_reg(d) ? d : "%rax";
        if (in->size == 1) emit("movsbq (%s), %s", p, r); else emit("movq (%s), %s", p, r);
        mov(r, d); return;
    }
    case I_STORE: {
        const char *p = in_reg(in->a, "%r10");
        if (in->size == 1) { emit("movq %s, %%rax", loc(in->b)); emit("movb %%al, (%s)", p); return; }
        const char *v = loc(in->b); if (is_mem(v)) v = in_reg(in->b, "%r11");
        emit("movq %s, (%s)", v, p); return;
    }
    case I_CALL:                                /* push every argument, then pop them into place: a parallel move */
        for (int k = 0; k < in->nargs; k++) emit("pushq %s", loc(in->args[k]));
        for (int k = in->nargs - 1; k >= 0; k--) emit("popq %s", argreg[k]);
        emit("movl $0, %%eax"); emit("call %s", in->sym);
        if (in->dst >= 0) mov("%rax", loc(in->dst));
        return;
    case I_RET:
        if (in->a >= 0) mov(loc(in->a), "%rax");
        emit("jmp .L.ret.%s", F->name); return;
    case I_JMP: if (in->t != next) emit("jmp .L.%s.%d", F->name, in->t->id); return;
    case I_BR: {
        Inst *pv = j > 0 ? blk->ins[j - 1] : NULL; const char *c = "ne";
        if (pv && is_cmp(pv->op) && pv->dst == in->a && A->uses[pv->dst] == 1) { compare(pv); c = cc(pv->op); }
        else emit("cmpq $0, %s", in_reg(in->a, "%r10"));
        if (in->t == next) emit("j%s .L.%s.%d", inverse(c), F->name, in->f->id);       /* fall through to t */
        else { emit("j%s .L.%s.%d", c, F->name, in->t->id); if (in->f != next) emit("jmp .L.%s.%d", F->name, in->f->id); }
        return;
    }
    default: fprintf(stderr, "gen_x86: unexpected op %d\n", in->op); exit(2);
    }
}

void gen_x86_func(IFunc *f, FILE *o, FILE *log) {
    out = o; F = f;
    out_of_ssa(f);
    A = linear_scan(f, &X86, log);
    ncs = 0; for (int i = 0; i < X86.ncallee; i++) ncs += A->callee_used[i];
    frame_bytes = f->frame + 8 * A->nspill;
    if ((8 * ncs + frame_bytes) % 16) frame_bytes += 8;          /* keep %rsp 16-byte aligned at calls */
    fprintf(out, "\t.text\n\t.globl %s\n%s:\n", f->name, f->name);
    emit("pushq %%rbp"); emit("movq %%rsp, %%rbp");
    for (int i = 0; i < X86.ncallee; i++) if (A->callee_used[i]) emit("pushq %s", rname[X86.ncaller + i]);
    if (frame_bytes) emit("subq $%d, %%rsp", frame_bytes);
    for (int k = 0; k < f->nparams; k++) emit("pushq %s", argreg[k]);            /* incoming arguments to their homes */
    for (int k = f->nparams - 1; k >= 0; k--) {
        int v = f->params[k];
        if (A->reg[v] >= 0 || A->spill[v] >= 0) emit("popq %s", loc(v)); else emit("addq $8, %%rsp");
    }
    for (int i = 0; i < f->nblocks; i++) {
        Block *b = f->blocks[i], *next = i + 1 < f->nblocks ? f->blocks[i + 1] : NULL;
        fprintf(out, ".L.%s.%d:\n", f->name, b->id);
        for (int j = 0; j < b->nins; j++) inst(b, j, next);
    }
    fprintf(out, ".L.ret.%s:\n", f->name);
    if (ncs) emit("leaq -%d(%%rbp), %%rsp", 8 * ncs); else emit("movq %%rbp, %%rsp");   /* drop the frame */
    for (int i = X86.ncallee - 1; i >= 0; i--) if (A->callee_used[i]) emit("popq %s", rname[X86.ncaller + i]);
    emit("popq %%rbp"); emit("ret");
}

void gen_x86_data(Program *p, FILE *o) {          /* globals and string literals, as in Lab 5 */
    for (int i = 0; i < p->nglobals; i++)
        fprintf(o, "\t.bss\n\t.globl %s\n\t.align 8\n%s:\n\t.zero %d\n", p->globals[i]->name, p->globals[i]->name, p->globals[i]->ty->size);
    if (p->nstrs) fprintf(o, "\t.section .rodata\n");
    for (int i = 0; i < p->nstrs; i++) {
        fprintf(o, ".L.str.%d:\n\t.byte ", i);
        for (int j = 0; j <= p->strs[i]->slen; j++) fprintf(o, "%d%s", j < p->strs[i]->slen ? (unsigned char)p->strs[i]->str[j] : 0, j < p->strs[i]->slen ? "," : "\n");
    }
}
