/* gen_rv.c - Lab 9: a RISC-V RV64 back end for the same register-allocated IR.
   The middle end, out-of-SSA translation and linear scan are shared with x86-64; only this file is new.
   Allocatable: caller-saved t0-t3, a6, a7; callee-saved s1-s11.  Scratch: t4, t5, t6 and a0.
   RISC-V is a load/store machine with three-operand instructions, so the selection rules differ from
   x86-64's: operands must be in registers, results go straight to their destination register, small
   constants fit in 12-bit immediates, and compares come in a different set (slt, seqz, snez). */
#include <stdlib.h>
#include <string.h>
#include "regalloc.h"

static FILE *out; static IFunc *F; static Alloc *A;
static int ncs, frame;                          /* callee-saved registers saved; total frame size */
static const char *rname[] = {"t0", "t1", "t2", "t3", "a6", "a7", "s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9", "s10", "s11"};
static Target RV = {6, 11};
#define emit(...) (fprintf(out, "\t" __VA_ARGS__), fputc('\n', out))

static int spill_off(int v) { return -16 - 8 * ncs - F->frame - 8 * (A->spill[v] + 1); }   /* from s0 */
static int imm12(int64_t v) { return v >= -2048 && v <= 2047; }
static const char *get(int v, const char *scratch) {         /* the value of v, in some register */
    if (A->is_const[v]) { if (A->cval[v] == 0) return "zero"; emit("li %s, %lld", scratch, (long long)A->cval[v]); return scratch; }
    if (A->reg[v] >= 0) return rname[A->reg[v]];
    if (A->spill[v] >= 0) { emit("ld %s, %d(s0)", scratch, spill_off(v)); return scratch; }
    return "zero";
}
static const char *dest(int v) { return A->reg[v] >= 0 ? rname[A->reg[v]] : "t6"; }   /* where to compute v */
static void put(int v, const char *r) {                       /* finish: store a spilled result */
    if (A->reg[v] < 0 && A->spill[v] >= 0) emit("sd %s, %d(s0)", r, spill_off(v));
}
static void mv(int dst, const char *src) {
    const char *d = dest(dst); if (strcmp(d, src)) emit("mv %s, %s", d, src); put(dst, d);
}
static int is_cmp(Op op) { return op >= I_EQ && op <= I_GE; }

static void cmp_value(Inst *in) {             /* dst = (a op b) as 0 or 1 */
    const char *a = get(in->a, "t4"), *b = get(in->b, "t5"), *d = dest(in->dst);
    switch (in->op) {
    case I_LT: emit("slt %s, %s, %s", d, a, b); break;
    case I_GT: emit("slt %s, %s, %s", d, b, a); break;
    case I_LE: emit("slt %s, %s, %s", d, b, a); emit("xori %s, %s, 1", d, d); break;
    case I_GE: emit("slt %s, %s, %s", d, a, b); emit("xori %s, %s, 1", d, d); break;
    case I_EQ: emit("sub %s, %s, %s", d, a, b); emit("seqz %s, %s", d, d); break;
    default:   emit("sub %s, %s, %s", d, a, b); emit("snez %s, %s", d, d); break;
    }
    put(in->dst, d);
}

static void inst(Block *blk, int j, Block *next) {
    Inst *in = blk->ins[j];
    const char *d;
    switch (in->op) {
    case I_CONST: return;
    case I_COPY: mv(in->dst, get(in->a, "t4")); return;
    case I_ADD: case I_SUB:
        if (A->is_const[in->b] && imm12(in->op == I_ADD ? A->cval[in->b] : -A->cval[in->b])) {   /* addi */
            const char *a = get(in->a, "t4"); d = dest(in->dst);
            emit("addi %s, %s, %lld", d, a, (long long)(in->op == I_ADD ? A->cval[in->b] : -A->cval[in->b])); put(in->dst, d); return;
        }
        /* fall through */
    case I_MUL: case I_DIV: case I_MOD: {
        const char *a = get(in->a, "t4"), *b = get(in->b, "t5"); d = dest(in->dst);
        const char *mn = in->op == I_ADD ? "add" : in->op == I_SUB ? "sub" : in->op == I_MUL ? "mul" : in->op == I_DIV ? "div" : "rem";
        emit("%s %s, %s, %s", mn, d, a, b); put(in->dst, d); return;
    }
    case I_EQ: case I_NE: case I_LT: case I_LE: case I_GT: case I_GE: {
        Inst *nx = j + 1 < blk->nins ? blk->ins[j + 1] : NULL;
        if (nx && nx->op == I_BR && nx->a == in->dst && A->uses[in->dst] == 1) return;   /* fused into the branch */
        cmp_value(in); return;
    }
    case I_NEG: { const char *a = get(in->a, "t4"); d = dest(in->dst); emit("neg %s, %s", d, a); put(in->dst, d); return; }
    case I_NOT: { const char *a = get(in->a, "t4"); d = dest(in->dst); emit("seqz %s, %s", d, a); put(in->dst, d); return; }
    case I_SEXT8: { const char *a = get(in->a, "t4"); d = dest(in->dst); emit("slli %s, %s, 56", d, a); emit("srai %s, %s, 56", d, d); put(in->dst, d); return; }
    case I_SLOT: d = dest(in->dst); emit("addi %s, s0, %d", d, (int)in->imm - 16 - 8 * ncs - F->frame); put(in->dst, d); return;
    case I_GLOBAL: d = dest(in->dst); emit("lla %s, %s", d, in->sym); put(in->dst, d); return;
    case I_STR: d = dest(in->dst); emit("lla %s, .L.str.%d", d, (int)in->imm); put(in->dst, d); return;
    case I_LOAD: { const char *p = get(in->a, "t4"); d = dest(in->dst); emit("%s %s, 0(%s)", in->size == 1 ? "lb" : "ld", d, p); put(in->dst, d); return; }
    case I_STORE: { const char *p = get(in->a, "t4"), *v = get(in->b, "t5"); emit("%s %s, 0(%s)", in->size == 1 ? "sb" : "sd", v, p); return; }
    case I_CALL:                                /* stage the arguments in the outgoing area, then load a0-a5 */
        for (int k = 0; k < in->nargs; k++) emit("sd %s, %d(sp)", get(in->args[k], "t4"), 8 * k);
        for (int k = 0; k < in->nargs; k++) emit("ld a%d, %d(sp)", k, 8 * k);
        emit("call %s", in->sym);
        if (in->dst >= 0) mv(in->dst, "a0");
        return;
    case I_RET: if (in->a >= 0) { const char *v = get(in->a, "t4"); if (strcmp(v, "a0")) emit("mv a0, %s", v); } emit("j .L.ret.%s", F->name); return;
    case I_JMP: if (in->t != next) emit("j .L.%s.%d", F->name, in->t->id); return;
    case I_BR: {
        Inst *pv = j > 0 ? blk->ins[j - 1] : NULL;
        const char *a, *b, *br;
        if (pv && is_cmp(pv->op) && pv->dst == in->a && A->uses[pv->dst] == 1) {
            a = get(pv->a, "t4"); b = get(pv->b, "t5");
            br = pv->op == I_EQ ? "beq" : pv->op == I_NE ? "bne" : pv->op == I_LT ? "blt" : pv->op == I_LE ? "ble" : pv->op == I_GT ? "bgt" : "bge";
        } else { a = get(in->a, "t4"); b = "zero"; br = "bne"; }
        static const char *inv[][2] = {{"beq", "bne"}, {"bne", "beq"}, {"blt", "bge"}, {"bge", "blt"}, {"ble", "bgt"}, {"bgt", "ble"}};
        if (in->t == next) {
            for (int k = 0; k < 6; k++) if (!strcmp(br, inv[k][0])) { br = inv[k][1]; break; }
            emit("%s %s, %s, .L.%s.%d", br, a, b, F->name, in->f->id);
        } else {
            emit("%s %s, %s, .L.%s.%d", br, a, b, F->name, in->t->id);
            if (in->f != next) emit("j .L.%s.%d", F->name, in->f->id);
        }
        return;
    }
    default: fprintf(stderr, "gen_rv: unexpected op %d\n", in->op); exit(2);
    }
}

void gen_rv_func(IFunc *f, FILE *o, FILE *log) {
    out = o; F = f;
    out_of_ssa(f);
    A = linear_scan(f, &RV, log);
    ncs = 0; for (int i = 0; i < RV.ncallee; i++) ncs += A->callee_used[i];
    /* frame, from s0 down: ra, old s0, callee-saved, slots, spills, then a 48-byte outgoing area at sp */
    frame = 16 + 8 * ncs + f->frame + 8 * A->nspill + 48;
    frame = (frame + 15) / 16 * 16;
    fprintf(out, "\t.text\n\t.globl %s\n\t.align 2\n%s:\n", f->name, f->name);
    emit("addi sp, sp, -%d", frame); emit("sd ra, %d(sp)", frame - 8); emit("sd s0, %d(sp)", frame - 16); emit("addi s0, sp, %d", frame);
    for (int i = 0, k = 0; i < RV.ncallee; i++) if (A->callee_used[i]) emit("sd %s, %d(s0)", rname[RV.ncaller + i], -24 - 8 * k++);
    for (int k = 0; k < f->nparams; k++) emit("sd a%d, %d(sp)", k, 8 * k);       /* incoming arguments to their homes */
    for (int k = 0; k < f->nparams; k++) {
        int v = f->params[k];
        if (A->reg[v] >= 0) emit("ld %s, %d(sp)", rname[A->reg[v]], 8 * k);
        else if (A->spill[v] >= 0) { emit("ld t6, %d(sp)", 8 * k); emit("sd t6, %d(s0)", spill_off(v)); }
    }
    for (int i = 0; i < f->nblocks; i++) {
        Block *b = f->blocks[i], *next = i + 1 < f->nblocks ? f->blocks[i + 1] : NULL;
        fprintf(out, ".L.%s.%d:\n", f->name, b->id);
        for (int j = 0; j < b->nins; j++) inst(b, j, next);
    }
    fprintf(out, ".L.ret.%s:\n", f->name);
    for (int i = 0, k = 0; i < RV.ncallee; i++) if (A->callee_used[i]) emit("ld %s, %d(s0)", rname[RV.ncaller + i], -24 - 8 * k++);
    emit("ld ra, %d(sp)", frame - 8); emit("ld s0, %d(sp)", frame - 16); emit("addi sp, sp, %d", frame); emit("ret");
}

void gen_rv_data(Program *p, FILE *o) {
    for (int i = 0; i < p->nglobals; i++)
        fprintf(o, "\t.bss\n\t.globl %s\n\t.align 3\n%s:\n\t.zero %d\n", p->globals[i]->name, p->globals[i]->name, p->globals[i]->ty->size);
    if (p->nstrs) fprintf(o, "\t.section .rodata\n");
    for (int i = 0; i < p->nstrs; i++) {
        fprintf(o, ".L.str.%d:\n\t.byte ", i);
        for (int j = 0; j <= p->strs[i]->slen; j++) fprintf(o, "%d%s", j < p->strs[i]->slen ? (unsigned char)p->strs[i]->str[j] : 0, j < p->strs[i]->slen ? "," : "\n");
    }
}
