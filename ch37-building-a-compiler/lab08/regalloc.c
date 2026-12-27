/* regalloc.c - Lab 8.
   Out of SSA: every phi becomes copies.  For phi k in block X, each predecessor P copies its incoming
   value into a fresh temporary t_k just before its terminator, and X starts with dst_k = t_k.  Reading
   all inputs into temporaries first makes the copies behave as one parallel assignment, which avoids the
   classic "swap" and "lost copy" bugs without splitting critical edges, at the price of extra moves.
   Allocation: Poletto and Sarkar's linear scan (1999).  Each virtual register gets one live interval
   [first, last] over a linear numbering of the instructions, extended to cover every block where the
   register is live.  Intervals are visited in order of start; one that crosses a call must get a
   callee-saved register; when no register is free, the interval that ends last is spilled to the stack. */
#include <stdlib.h>
#include <string.h>
#include "regalloc.h"

static int new_vreg(IFunc *f) { PUSH(f->vname, f->nvregs, NULL); return f->nvregs - 1; }
static Inst *mkcopy(int dst, int src) { Inst *i = calloc(1, sizeof *i); i->op = I_COPY; i->dst = dst; i->a = src; i->b = -1; return i; }
static void insert(Block *b, int at, Inst *in) {
    PUSH(b->ins, b->nins, in);
    memmove(b->ins + at + 1, b->ins + at, (b->nins - 1 - at) * sizeof *b->ins);
    b->ins[at] = in;
}

void out_of_ssa(IFunc *f) {
    for (int i = 0; i < f->nblocks; i++) {
        Block *x = f->blocks[i];
        int nphi = 0; while (nphi < x->nins && x->ins[nphi]->op == I_PHI) nphi++;
        for (int k = 0; k < nphi; k++) {
            Inst *phi = x->ins[k]; int t = new_vreg(f);
            for (int a = 0; a < phi->nargs; a++) { Block *p = phi->phiblk[a]; insert(p, p->nins - 1, mkcopy(t, phi->args[a])); }
            x->ins[k] = mkcopy(phi->dst, t);
        }
    }
}

/* ---------- liveness ---------- */
static void uses_of(Inst *in, int *out, int *n) {
    *n = 0;
    if (in->a >= 0) out[(*n)++] = in->a;
    if (in->b >= 0) out[(*n)++] = in->b;
    if (in->op == I_CALL) for (int k = 0; k < in->nargs; k++) out[(*n)++] = in->args[k];
}

Alloc *linear_scan(IFunc *f, Target *t, FILE *log) {
    int nv = f->nvregs, nb = f->nblocks;
    Alloc *A = calloc(1, sizeof *A);
    A->reg = malloc(nv * sizeof(int)); A->spill = malloc(nv * sizeof(int));
    A->is_const = calloc(nv, 1); A->cval = calloc(nv, sizeof(int64_t)); A->uses = calloc(nv, sizeof(int));
    A->callee_used = calloc(t->ncallee + 1, 1);
    for (int v = 0; v < nv; v++) { A->reg[v] = -1; A->spill[v] = -1; }
    int u[16], nu;
    for (int i = 0; i < nb; i++) for (int j = 0; j < f->blocks[i]->nins; j++) {
        Inst *in = f->blocks[i]->ins[j];
        if (in->op == I_CONST) { A->is_const[in->dst] = 1; A->cval[in->dst] = in->imm; }
        uses_of(in, u, &nu); for (int k = 0; k < nu; k++) A->uses[u[k]]++;
    }
    /* a register defined by a constant in more than one place (possible after out-of-SSA) is a variable */
    int *ndef = calloc(nv, sizeof(int));
    for (int i = 0; i < nb; i++) for (int j = 0; j < f->blocks[i]->nins; j++) if (f->blocks[i]->ins[j]->dst >= 0) ndef[f->blocks[i]->ins[j]->dst]++;
    for (int v = 0; v < nv; v++) if (ndef[v] != 1) A->is_const[v] = 0;
    /* number the instructions: block i occupies [bstart[i], bend[i]] */
    int *bstart = malloc(nb * sizeof(int)), *bend = malloc(nb * sizeof(int)), pos = 0;
    for (int i = 0; i < nb; i++) { bstart[i] = pos; pos += f->blocks[i]->nins * 2; bend[i] = pos - 1; }
    /* live-in / live-out by iterating the dataflow equations backwards to a fixed point */
    int W = (nv + 63) / 64;
    uint64_t *in_ = calloc((size_t)nb * W, 8), *out_ = calloc((size_t)nb * W, 8), *def = calloc((size_t)nb * W, 8), *use = calloc((size_t)nb * W, 8);
#define BIT(s, b, v) ((s)[(size_t)(b) * W + (v) / 64] & (1ULL << ((v) % 64)))
#define SET(s, b, v) ((s)[(size_t)(b) * W + (v) / 64] |= (1ULL << ((v) % 64)))
    for (int i = 0; i < nb; i++) for (int j = 0; j < f->blocks[i]->nins; j++) {
        Inst *in = f->blocks[i]->ins[j];
        uses_of(in, u, &nu);
        for (int k = 0; k < nu; k++) if (!A->is_const[u[k]] && !BIT(def, i, u[k])) SET(use, i, u[k]);
        if (in->dst >= 0) SET(def, i, in->dst);
    }
    for (int changed = 1; changed;) {
        changed = 0;
        for (int i = nb - 1; i >= 0; i--) {
            Block *b = f->blocks[i];
            for (int w = 0; w < W; w++) {
                uint64_t o = 0;
                for (int s = 0; s < b->nsuccs; s++) o |= in_[(size_t)b->succs[s]->id * W + w];
                uint64_t n = use[(size_t)i * W + w] | (o & ~def[(size_t)i * W + w]);
                if (o != out_[(size_t)i * W + w] || n != in_[(size_t)i * W + w]) changed = 1;
                out_[(size_t)i * W + w] = o; in_[(size_t)i * W + w] = n;
            }
        }
    }
    /* intervals: from the first position to the last where the vreg is defined, used or live */
    int *start = malloc(nv * sizeof(int)), *end = malloc(nv * sizeof(int));
    for (int v = 0; v < nv; v++) { start[v] = 1 << 30; end[v] = -1; }
#define TOUCH(v, p) do { if ((p) < start[v]) start[v] = (p); if ((p) > end[v]) end[v] = (p); } while (0)
    for (int v = 0; v < f->nparams; v++) TOUCH(f->params[v], 0);
    for (int i = 0; i < nb; i++) {
        for (int v = 0; v < nv; v++) {
            if (BIT(in_, i, v)) TOUCH(v, bstart[i]);
            if (BIT(out_, i, v)) TOUCH(v, bend[i]);
        }
        for (int j = 0; j < f->blocks[i]->nins; j++) {
            Inst *in = f->blocks[i]->ins[j]; int p = bstart[i] + 2 * j;
            uses_of(in, u, &nu); for (int k = 0; k < nu; k++) if (!A->is_const[u[k]]) TOUCH(u[k], p);
            if (in->dst >= 0 && !A->is_const[in->dst]) TOUCH(in->dst, p + 1);   /* defined just after its operands are read */
        }
    }
    /* call positions: an interval that contains one must survive the call */
    int *calls = NULL, ncalls = 0;
    for (int i = 0; i < nb; i++) for (int j = 0; j < f->blocks[i]->nins; j++)
        if (f->blocks[i]->ins[j]->op == I_CALL) { int p = bstart[i] + 2 * j; PUSH(calls, ncalls, p); }
    /* linear scan */
    int *order = malloc(nv * sizeof(int)), n = 0;
    for (int v = 0; v < nv; v++) if (end[v] >= 0) order[n++] = v;
    for (int a = 1; a < n; a++) { int v = order[a], b = a; while (b > 0 && start[order[b - 1]] > start[v]) { order[b] = order[b - 1]; b--; } order[b] = v; }
    int R = t->ncaller + t->ncallee;
    int *holder = malloc(R * sizeof(int)); for (int r = 0; r < R; r++) holder[r] = -1;
    A->nintervals = n;
    for (int a = 0; a < n; a++) {
        int v = order[a];
        for (int r = 0; r < R; r++) if (holder[r] >= 0 && end[holder[r]] < start[v]) holder[r] = -1;   /* expire */
        int crosses = 0;
        for (int c = 0; c < ncalls; c++) if (start[v] < calls[c] && calls[c] < end[v]) { crosses = 1; break; }
        int lo = crosses ? t->ncaller : 0, got = -1;
        for (int r = lo; r < R; r++) if (holder[r] < 0) { got = r; break; }
        if (got < 0) {                     /* spill whichever eligible interval ends last: v or a holder */
            int victim = -1;
            for (int r = lo; r < R; r++) if (victim < 0 || end[holder[r]] > end[holder[victim]]) victim = r;
            if (victim >= 0 && end[holder[victim]] > end[v]) {
                int w = holder[victim]; A->reg[w] = -1; A->spill[w] = A->nspill++; A->nspilled++;
                got = victim;
            } else { A->spill[v] = A->nspill++; A->nspilled++; continue; }
        }
        holder[got] = v; A->reg[v] = got;
        if (got >= t->ncaller) A->callee_used[got - t->ncaller] = 1;
    }
    if (log) fprintf(log, "%s: %d intervals, %d spilled, %d calls\n", f->name, n, A->nspilled, ncalls);
    free(bstart); free(bend); free(in_); free(out_); free(def); free(use); free(start); free(end); free(order); free(holder); free(calls); free(ndef);
    return A;
}
