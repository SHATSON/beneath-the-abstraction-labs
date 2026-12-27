/* gen_llvm.c - Lab 10: emit LLVM IR from Tiny's SSA IR, and let LLVM do the rest.
   The mapping is almost one to one: Tiny's IR is already in SSA form with phis, so every virtual register
   becomes an LLVM value %vN.  Tiny's IR has one type, a 64-bit integer, used for addresses too, so loads and
   stores convert with inttoptr; stack slots are allocas, globals are LLVM globals.  External functions are
   declared variadic, which makes calls to printf set %al correctly and is harmless for the others. */
#include <stdlib.h>
#include <string.h>
#include "ir.h"

static FILE *out; static IFunc *F;
static char **externs; static int nexterns;
static void val(int v) { fprintf(out, "%%v%d", v); }
static const char *icmp(Op op) { return op == I_EQ ? "eq" : op == I_NE ? "ne" : op == I_LT ? "slt" : op == I_LE ? "sle" : op == I_GT ? "sgt" : "sge"; }
static int is_tiny_func(IProgram *ip, const char *name) {
    for (int i = 0; i < ip->nfuncs; i++) if (!strcmp(ip->funcs[i]->name, name)) return 1;
    return 0;
}

static void func(IProgram *ip, IFunc *f) {
    F = f;
    fprintf(out, "define i64 @%s(", f->name);
    for (int i = 0; i < f->nparams; i++) { fprintf(out, "%si64 ", i ? ", " : ""); val(f->params[i]); }
    fprintf(out, ") {\n");
    fprintf(out, "entry:\n");                       /* LLVM's entry block may not be a branch target, so add one */
    if (f->frame) fprintf(out, "  %%frame = alloca [%d x i8], align 16\n", f->frame);   /* all stack slots in one */
    fprintf(out, "  br label %%b%d\n", f->blocks[0]->id);
    for (int i = 0; i < f->nblocks; i++) {
        Block *b = f->blocks[i];
        fprintf(out, "b%d:\n", b->id);
        for (int j = 0; j < b->nins; j++) {
            Inst *in = b->ins[j];
            fputs("  ", out);
            switch (in->op) {
            case I_CONST: val(in->dst); fprintf(out, " = add i64 0, %lld\n", (long long)in->imm); break;
            case I_COPY: val(in->dst); fputs(" = add i64 0, ", out); val(in->a); fputc('\n', out); break;
            case I_ADD: case I_SUB: case I_MUL: case I_DIV: case I_MOD: {
                const char *mn[] = {"add", "sub", "mul", "sdiv", "srem"};
                val(in->dst); fprintf(out, " = %s i64 ", mn[in->op - I_ADD]); val(in->a); fputs(", ", out); val(in->b); fputc('\n', out); break;
            }
            case I_EQ: case I_NE: case I_LT: case I_LE: case I_GT: case I_GE:
                fprintf(out, "%%c%d = icmp %s i64 ", in->dst, icmp(in->op)); val(in->a); fputs(", ", out); val(in->b);
                fputs("\n  ", out); val(in->dst); fprintf(out, " = zext i1 %%c%d to i64\n", in->dst); break;
            case I_NEG: val(in->dst); fputs(" = sub i64 0, ", out); val(in->a); fputc('\n', out); break;
            case I_NOT:
                fprintf(out, "%%c%d = icmp eq i64 ", in->dst); val(in->a); fputs(", 0\n  ", out);
                val(in->dst); fprintf(out, " = zext i1 %%c%d to i64\n", in->dst); break;
            case I_SEXT8:
                fprintf(out, "%%t%d = trunc i64 ", in->dst); val(in->a); fputs(" to i8\n  ", out);
                val(in->dst); fprintf(out, " = sext i8 %%t%d to i64\n", in->dst); break;
            case I_SLOT:
                fprintf(out, "%%p%d = getelementptr i8, ptr %%frame, i64 %lld\n  ", in->dst, (long long)in->imm);
                val(in->dst); fprintf(out, " = ptrtoint ptr %%p%d to i64\n", in->dst); break;
            case I_GLOBAL: val(in->dst); fprintf(out, " = ptrtoint ptr @%s to i64\n", in->sym); break;
            case I_STR: val(in->dst); fprintf(out, " = ptrtoint ptr @.str.%d to i64\n", (int)in->imm); break;
            case I_LOAD:
                fprintf(out, "%%p%d = inttoptr i64 ", in->dst); val(in->a); fputs(" to ptr\n  ", out);
                if (in->size == 1) { fprintf(out, "%%t%d = load i8, ptr %%p%d\n  ", in->dst, in->dst); val(in->dst); fprintf(out, " = sext i8 %%t%d to i64\n", in->dst); }
                else { val(in->dst); fprintf(out, " = load i64, ptr %%p%d, align 8\n", in->dst); }
                break;
            case I_STORE: {
                static int k; k++;
                fprintf(out, "%%sp%d = inttoptr i64 ", k); val(in->a); fputs(" to ptr\n  ", out);
                if (in->size == 1) { fprintf(out, "%%st%d = trunc i64 ", k); val(in->b); fprintf(out, " to i8\n  store i8 %%st%d, ptr %%sp%d\n", k, k); }
                else { fputs("store i64 ", out); val(in->b); fprintf(out, ", ptr %%sp%d, align 8\n", k); }
                break;
            }
            case I_CALL: {
                int tiny = is_tiny_func(ip, in->sym);
                if (!tiny) { int seen = 0; for (int e = 0; e < nexterns; e++) seen |= !strcmp(externs[e], in->sym); if (!seen) PUSH(externs, nexterns, in->sym); }
                if (in->dst >= 0) { val(in->dst); fputs(" = ", out); }
                fprintf(out, "call i64 %s@%s(", tiny ? "" : "(...) ", in->sym);
                for (int a = 0; a < in->nargs; a++) { fprintf(out, "%si64 ", a ? ", " : ""); val(in->args[a]); }
                fputs(")\n", out); break;
            }
            case I_PHI:
                val(in->dst); fputs(" = phi i64 ", out);
                for (int a = 0; a < in->nargs; a++) { fprintf(out, "%s[ ", a ? ", " : ""); val(in->args[a]); fprintf(out, ", %%b%d ]", in->phiblk[a]->id); }
                fputc('\n', out); break;
            case I_JMP: fprintf(out, "br label %%b%d\n", in->t->id); break;
            case I_BR:
                fprintf(out, "%%bc%d.%d = icmp ne i64 ", b->id, j); val(in->a);
                fprintf(out, ", 0\n  br i1 %%bc%d.%d, label %%b%d, label %%b%d\n", b->id, j, in->t->id, in->f->id); break;
            case I_RET: if (in->a >= 0) { fputs("ret i64 ", out); val(in->a); fputc('\n', out); } else fputs("ret i64 0\n", out); break;
            }
        }
    }
    fprintf(out, "}\n\n");
}

void gen_llvm(IProgram *ip, FILE *o) {
    out = o; nexterns = 0;
    Program *p = ip->ast;
    fprintf(out, "target triple = \"x86_64-pc-linux-gnu\"\n\n");
    for (int i = 0; i < p->nglobals; i++) fprintf(out, "@%s = global [%d x i8] zeroinitializer, align 8\n", p->globals[i]->name, p->globals[i]->ty->size);
    for (int i = 0; i < p->nstrs; i++) {
        fprintf(out, "@.str.%d = private constant [%d x i8] c\"", i, p->strs[i]->slen + 1);
        for (int j = 0; j < p->strs[i]->slen; j++) { unsigned char c = p->strs[i]->str[j]; if (c >= 32 && c < 127 && c != '"' && c != '\\') fputc(c, out); else fprintf(out, "\\%02X", c); }
        fprintf(out, "\\00\"\n");
    }
    fputc('\n', out);
    for (int i = 0; i < ip->nfuncs; i++) func(ip, ip->funcs[i]);
    for (int i = 0; i < nexterns; i++) fprintf(out, "declare i64 @%s(...)\n", externs[i]);
}
