/* irutil.c - building the control-flow graph, printing IR, and an IR interpreter used as a test oracle. */
#include <stdlib.h>
#include <string.h>
#include "ir.h"

int is_terminator(Op op) { return op == I_JMP || op == I_BR || op == I_RET; }

void compute_cfg(IFunc *f) {
    for (int i = 0; i < f->nblocks; i++) { f->blocks[i]->npreds = f->blocks[i]->nsuccs = 0; }
    for (int i = 0; i < f->nblocks; i++) {
        Block *b = f->blocks[i];
        if (!b->nins || !is_terminator(b->ins[b->nins - 1]->op)) {   /* an empty trailing block: make it return */
            Inst *r = calloc(1, sizeof *r); r->op = I_RET; r->dst = r->a = r->b = -1; PUSH(b->ins, b->nins, r);
        }
        Inst *t = b->ins[b->nins - 1];
        Block *s[2] = {t->op == I_JMP || t->op == I_BR ? t->t : NULL, t->op == I_BR ? t->f : NULL};
        for (int k = 0; k < 2; k++) if (s[k]) { PUSH(b->succs, b->nsuccs, s[k]); PUSH(s[k]->preds, s[k]->npreds, b); }
    }
}

static const char *opname[] = {"const", "copy", "add", "sub", "mul", "div", "mod", "eq", "ne", "lt", "le", "gt", "ge",
                               "neg", "not", "sext8", "slot", "global", "str", "load", "store", "call", "phi", "jmp", "br", "ret"};
static void reg(IFunc *f, int r, FILE *out) {
    if (f->vname[r]) fprintf(out, "%%%d.%s", r, f->vname[r]); else fprintf(out, "%%%d", r);
}
void print_ifunc(IFunc *f, FILE *out) {
    fprintf(out, "func %s(", f->name);
    for (int i = 0; i < f->nparams; i++) { if (i) fprintf(out, ", "); reg(f, f->params[i], out); }
    fprintf(out, ")  frame=%d\n", f->frame);
    for (int i = 0; i < f->nblocks; i++) {
        Block *b = f->blocks[i];
        fprintf(out, "b%d:", b->id);
        if (b->npreds) { fprintf(out, "  ; preds"); for (int k = 0; k < b->npreds; k++) fprintf(out, " b%d", b->preds[k]->id); }
        fputc('\n', out);
        for (int j = 0; j < b->nins; j++) {
            Inst *in = b->ins[j];
            fputs("    ", out);
            if (in->dst >= 0) { reg(f, in->dst, out); fputs(" = ", out); }
            fputs(opname[in->op], out);
            switch (in->op) {
            case I_CONST: fprintf(out, " %lld", (long long)in->imm); break;
            case I_SLOT: fprintf(out, " %lld", (long long)in->imm); break;
            case I_STR: fprintf(out, " .L.str.%lld", (long long)in->imm); break;
            case I_GLOBAL: fprintf(out, " %s", in->sym); break;
            case I_LOAD: fprintf(out, "%d ", in->size); reg(f, in->a, out); break;
            case I_STORE: fprintf(out, "%d ", in->size); reg(f, in->a, out); fputs(", ", out); reg(f, in->b, out); break;
            case I_CALL: fprintf(out, " %s(", in->sym); for (int k = 0; k < in->nargs; k++) { if (k) fputs(", ", out); reg(f, in->args[k], out); } fputc(')', out); break;
            case I_PHI: for (int k = 0; k < in->nargs; k++) { fprintf(out, "%s [b%d: ", k ? "," : "", in->phiblk[k]->id); reg(f, in->args[k], out); fputc(']', out); } break;
            case I_JMP: fprintf(out, " b%d", in->t->id); break;
            case I_BR: fputc(' ', out); reg(f, in->a, out); fprintf(out, ", b%d, b%d", in->t->id, in->f->id); break;
            case I_RET: if (in->a >= 0) { fputc(' ', out); reg(f, in->a, out); } break;
            default: fputc(' ', out); reg(f, in->a, out); if (in->b >= 0) { fputs(", ", out); reg(f, in->b, out); }
            }
            fputc('\n', out);
        }
    }
}

/* ---- the interpreter: slow, simple, and independent of any back end ---- */
static IProgram *IP; static long steps;
typedef struct { char *name; char *mem; } GMem;
static GMem *gmem; static int ngmem;
static char *global_addr(char *name) {
    for (int i = 0; i < ngmem; i++) if (!strcmp(gmem[i].name, name)) return gmem[i].mem;
    for (int i = 0; i < IP->ast->nglobals; i++)
        if (!strcmp(IP->ast->globals[i]->name, name)) { GMem g = {name, calloc(1, IP->ast->globals[i]->ty->size)}; PUSH(gmem, ngmem, g); return g.mem; }
    fprintf(stderr, "interp: no global %s\n", name); exit(2);
}
static int64_t call(char *name, int64_t *args, int nargs);
static int64_t run(IFunc *f, int64_t *args) {
    int64_t *r = calloc(f->nvregs, sizeof *r), *tmp = calloc(f->nvregs + 1, sizeof *tmp);
    char *frame = calloc(1, f->frame + 8);
    for (int i = 0; i < f->nparams; i++) r[f->params[i]] = args[i];
    Block *b = f->blocks[0], *prev = NULL;
    for (;;) {
        int nphi = 0;                                  /* phis read their inputs all at once, on block entry */
        for (; nphi < b->nins && b->ins[nphi]->op == I_PHI; nphi++) {
            Inst *in = b->ins[nphi]; int k = 0;
            while (in->phiblk[k] != prev) k++;
            tmp[nphi] = r[in->args[k]];
        }
        for (int j = 0; j < nphi; j++) r[b->ins[j]->dst] = tmp[j];
        for (int j = nphi; j < b->nins; j++) {
            Inst *in = b->ins[j]; int64_t x = in->a >= 0 ? r[in->a] : 0, y = in->b >= 0 ? r[in->b] : 0, v = 0;
            steps++;
            switch (in->op) {
            case I_CONST: v = in->imm; break;
            case I_COPY: v = x; break;
            case I_ADD: v = x + y; break; case I_SUB: v = x - y; break; case I_MUL: v = x * y; break;
            case I_DIV: v = x / y; break; case I_MOD: v = x % y; break;
            case I_EQ: v = x == y; break; case I_NE: v = x != y; break; case I_LT: v = x < y; break;
            case I_LE: v = x <= y; break; case I_GT: v = x > y; break; case I_GE: v = x >= y; break;
            case I_NEG: v = -x; break; case I_NOT: v = !x; break; case I_SEXT8: v = (int8_t)x; break;
            case I_SLOT: v = (int64_t)(frame + in->imm); break;
            case I_GLOBAL: v = (int64_t)global_addr(in->sym); break;
            case I_STR: v = (int64_t)IP->ast->strs[in->imm]->str; break;
            case I_LOAD: v = in->size == 1 ? *(int8_t *)x : *(int64_t *)x; break;
            case I_STORE: if (in->size == 1) *(int8_t *)x = (int8_t)y; else *(int64_t *)x = y; continue;
            case I_CALL: {
                int64_t a[6]; for (int k = 0; k < in->nargs; k++) a[k] = r[in->args[k]];
                v = call(in->sym, a, in->nargs); if (in->dst < 0) continue; break;
            }
            case I_JMP: prev = b; b = in->t; goto next;
            case I_BR: prev = b; b = x ? in->t : in->f; goto next;
            case I_RET: free(r); free(tmp); free(frame); return x;
            default: fprintf(stderr, "interp: bad op\n"); exit(2);
            }
            r[in->dst] = v;
        }
        fprintf(stderr, "interp: fell off block b%d\n", b->id); exit(2);
    next:;
    }
}
static int64_t call(char *name, int64_t *a, int nargs) {
    for (int i = 0; i < IP->nfuncs; i++) if (!strcmp(IP->funcs[i]->name, name)) return run(IP->funcs[i], a);
    if (!strcmp(name, "printf")) return printf((char *)a[0], a[1], a[2], a[3], a[4], a[5]);
    if (!strcmp(name, "putchar")) return putchar((int)a[0]);
    fprintf(stderr, "interp: unknown function %s (%d args)\n", name, nargs); exit(2);
}
int64_t interp_program(IProgram *ip) {
    IP = ip; steps = 0;
    int64_t r = call("main", NULL, 0);
    fflush(stdout); fprintf(stderr, "[interp: %ld IR instructions executed]\n", steps);
    return r;
}
