/* gen_tir.c - Lab 11: print tc's optimised SSA IR in a plain, one-instruction-per-line text form
   ("Tiny IR", .tir) that a separate program can read.  tc-cl, a Rust program, turns it into Cranelift IR.
   Every line is a keyword followed by space-separated fields; -1 means "none". */
#include "ir.h"

static const char *names[] = {
    [I_ADD] = "add", [I_SUB] = "sub", [I_MUL] = "mul", [I_DIV] = "div", [I_MOD] = "mod",
    [I_EQ] = "eq", [I_NE] = "ne", [I_LT] = "lt", [I_LE] = "le", [I_GT] = "gt", [I_GE] = "ge",
};

void gen_tir(IProgram *ip, FILE *out) {
    Program *p = ip->ast;
    for (int i = 0; i < p->nglobals; i++) fprintf(out, "global %s %d\n", p->globals[i]->name, p->globals[i]->ty->size);
    for (int i = 0; i < p->nstrs; i++) {                      /* string bytes in hex, so no escaping is needed */
        fprintf(out, "string %d ", i);
        for (int j = 0; j < p->strs[i]->slen; j++) fprintf(out, "%02x", (unsigned char)p->strs[i]->str[j]);
        fprintf(out, "00\n");
    }
    for (int i = 0; i < ip->nfuncs; i++) {
        IFunc *f = ip->funcs[i];
        fprintf(out, "func %s %d %d", f->name, f->frame, f->nparams);
        for (int k = 0; k < f->nparams; k++) fprintf(out, " %d", f->params[k]);
        fputc('\n', out);
        for (int j = 0; j < f->nblocks; j++) {
            Block *b = f->blocks[j];
            fprintf(out, "block %d\n", b->id);
            for (int k = 0; k < b->nins; k++) {
                Inst *in = b->ins[k];
                switch (in->op) {
                case I_CONST: fprintf(out, "const %d %lld\n", in->dst, (long long)in->imm); break;
                case I_COPY: fprintf(out, "copy %d %d\n", in->dst, in->a); break;
                case I_ADD: case I_SUB: case I_MUL: case I_DIV: case I_MOD:
                case I_EQ: case I_NE: case I_LT: case I_LE: case I_GT: case I_GE:
                    fprintf(out, "%s %d %d %d\n", names[in->op], in->dst, in->a, in->b); break;
                case I_NEG: fprintf(out, "neg %d %d\n", in->dst, in->a); break;
                case I_NOT: fprintf(out, "not %d %d\n", in->dst, in->a); break;
                case I_SEXT8: fprintf(out, "sext8 %d %d\n", in->dst, in->a); break;
                case I_SLOT: fprintf(out, "slot %d %lld\n", in->dst, (long long)in->imm); break;
                case I_GLOBAL: fprintf(out, "addr %d %s\n", in->dst, in->sym); break;
                case I_STR: fprintf(out, "straddr %d %d\n", in->dst, (int)in->imm); break;
                case I_LOAD: fprintf(out, "load %d %d %d\n", in->size, in->dst, in->a); break;
                case I_STORE: fprintf(out, "store %d %d %d\n", in->size, in->a, in->b); break;
                case I_CALL:
                    fprintf(out, "call %d %s %d", in->dst, in->sym, in->nargs);
                    for (int a = 0; a < in->nargs; a++) fprintf(out, " %d", in->args[a]);
                    fputc('\n', out); break;
                case I_PHI:
                    fprintf(out, "phi %d %d", in->dst, in->nargs);
                    for (int a = 0; a < in->nargs; a++) fprintf(out, " %d %d", in->phiblk[a]->id, in->args[a]);
                    fputc('\n', out); break;
                case I_JMP: fprintf(out, "jmp %d\n", in->t->id); break;
                case I_BR: fprintf(out, "br %d %d %d\n", in->a, in->t->id, in->f->id); break;
                case I_RET: fprintf(out, "ret %d\n", in->a); break;
                }
            }
        }
        fprintf(out, "end\n");
    }
}
