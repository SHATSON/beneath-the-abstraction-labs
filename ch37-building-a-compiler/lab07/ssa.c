/* ssa.c - Lab 7: SSA construction (Cytron et al., 1991) and optimisations on SSA form.
     1. delete unreachable blocks; compute dominators (Cooper, Harvey and Kennedy's iterative algorithm),
        the dominator tree and dominance frontiers;
     2. place phi instructions at the iterated dominance frontier of every variable's definitions, then
        rename so that every virtual register is assigned exactly once;
     3. conditional constant propagation with the lattice and executable-edge rule of Wegman and Zadeck's
        SCCP (1991): find every value that is a compile-time constant, assuming branches whose conditions
        are constant go only one way.  It iterates over all instructions until nothing changes, rather
        than using SCCP's two worklists: the same answer, found more slowly;
     4. dead-code elimination: delete every instruction whose result is never used and that has no
        side effect, then every block that is no longer reachable;
     5. control-flow simplification: thread jumps through empty blocks and merge straight-line blocks. */
#include <stdlib.h>
#include <string.h>
#include "ir.h"

static IFunc *F;

/* ---------- reachability, ordering, dominators ---------- */
static void dfs(Block *b, Block ***order, int *n) {
    b->visited = 1;
    for (int i = 0; i < b->nsuccs; i++) if (!b->succs[i]->visited) dfs(b->succs[i], order, n);
    PUSH(*order, *n, b);                                   /* postorder */
}
static void remove_unreachable(void) {
    for (int i = 0; i < F->nblocks; i++) F->blocks[i]->visited = 0;
    Block **post = NULL; int n = 0; dfs(F->blocks[0], &post, &n);
    Block **keep = NULL; int nk = 0;
    for (int i = 0; i < F->nblocks; i++) if (F->blocks[i]->visited) PUSH(keep, nk, F->blocks[i]);
    for (int i = 0; i < nk; i++) {                         /* drop phi inputs from deleted predecessors */
        Block *b = keep[i];
        for (int j = 0; j < b->nins && b->ins[j]->op == I_PHI; j++) {
            Inst *p = b->ins[j]; int w = 0;
            for (int k = 0; k < p->nargs; k++) if (p->phiblk[k]->visited) { p->args[w] = p->args[k]; p->phiblk[w] = p->phiblk[k]; w++; }
            p->nargs = w;
        }
    }
    F->blocks = keep; F->nblocks = nk;
    for (int i = 0; i < nk; i++) F->blocks[i]->id = i;
    compute_cfg(F);
    free(post);
}
static Block **rpo; static int nrpo;
static Block *intersect(Block *a, Block *b) {
    while (a != b) { while (a->rpo > b->rpo) a = a->idom; while (b->rpo > a->rpo) b = b->idom; }
    return a;
}
static void dominators(void) {
    for (int i = 0; i < F->nblocks; i++) { Block *b = F->blocks[i]; b->visited = 0; b->idom = NULL; b->nkids = b->ndf = 0; }
    Block **post = NULL; int n = 0; dfs(F->blocks[0], &post, &n);
    rpo = malloc(n * sizeof *rpo); nrpo = n;
    for (int i = 0; i < n; i++) { rpo[i] = post[n - 1 - i]; rpo[i]->rpo = i; }
    Block *entry = rpo[0]; entry->idom = entry;
    for (int changed = 1; changed;) {                      /* iterate to a fixed point, in reverse postorder */
        changed = 0;
        for (int i = 1; i < n; i++) {
            Block *b = rpo[i], *d = NULL;
            for (int k = 0; k < b->npreds; k++) if (b->preds[k]->idom) d = d ? intersect(b->preds[k], d) : b->preds[k];
            if (d != b->idom) { b->idom = d; changed = 1; }
        }
    }
    for (int i = 1; i < n; i++) PUSH(rpo[i]->idom->kids, rpo[i]->idom->nkids, rpo[i]);
    for (int i = 0; i < n; i++) {                          /* dominance frontiers: walk up from each join's preds */
        Block *b = rpo[i];
        if (b->npreds < 2) continue;
        for (int k = 0; k < b->npreds; k++)
            for (Block *r = b->preds[k]; r != b->idom; r = r->idom) {
                int seen = 0; for (int j = 0; j < r->ndf; j++) seen |= r->df[j] == b;
                if (!seen) PUSH(r->df, r->ndf, b);
            }
    }
    free(post);
}

/* ---------- phi placement and renaming ---------- */
static int **stacks; static int *nstack;
static int undef_reg;                                       /* used on paths where a variable was never assigned */
static int top(int v) { return nstack[v] ? stacks[v][nstack[v] - 1] : (v < 0 ? v : undef_reg); }
static int fresh(int v) { int r = F->nvregs; PUSH(F->vname, F->nvregs, F->vname[v]); PUSH(stacks[v], nstack[v], r); return r; }
static char *is_var;
static void rename_block(Block *b) {
    int *saved = malloc(F->nvregs * sizeof(int)); int nv = F->nvregs;
    for (int v = 0; v < nv; v++) saved[v] = is_var[v] ? nstack[v] : 0;
    for (int j = 0; j < b->nins; j++) {
        Inst *in = b->ins[j];
        if (in->op != I_PHI) {                              /* uses first, then the definition */
            if (in->a >= 0 && is_var[in->a]) in->a = top(in->a);
            if (in->b >= 0 && is_var[in->b]) in->b = top(in->b);
            if (in->op == I_CALL) for (int k = 0; k < in->nargs; k++) if (is_var[in->args[k]]) in->args[k] = top(in->args[k]);
        }
        if (in->dst >= 0 && in->dst < nv && is_var[in->dst]) in->dst = fresh(in->dst);
    }
    for (int s = 0; s < b->nsuccs; s++) {                   /* fill in this block's slot in each successor's phis */
        Block *succ = b->succs[s];
        for (int j = 0; j < succ->nins && succ->ins[j]->op == I_PHI; j++) {
            Inst *p = succ->ins[j];
            for (int k = 0; k < p->nargs; k++) if (p->phiblk[k] == b && p->args[k] >= 0 && p->args[k] < nv && is_var[p->args[k]]) p->args[k] = top(p->args[k]);
        }
    }
    for (int k = 0; k < b->nkids; k++) rename_block(b->kids[k]);
    for (int v = 0; v < nv; v++) if (is_var[v]) nstack[v] = saved[v];
    free(saved);
}
static int phis_placed;
static void to_ssa(void) {
    int nv = F->nvregs;
    int *ndefs = calloc(nv, sizeof(int));
    for (int i = 0; i < F->nblocks; i++) for (int j = 0; j < F->blocks[i]->nins; j++) if (F->blocks[i]->ins[j]->dst >= 0) ndefs[F->blocks[i]->ins[j]->dst]++;
    is_var = calloc(nv + 1, 1);
    for (int v = 0; v < nv; v++) is_var[v] = ndefs[v] > 1 || (F->vname[v] && ndefs[v] > 0);   /* variables, not temporaries */
    for (int i = 0; i < F->nparams; i++) is_var[F->params[i]] = 0;
    /* an explicit "undefined" value for variables read before any assignment */
    undef_reg = F->nvregs; PUSH(F->vname, F->nvregs, NULL);
    Inst *u = calloc(1, sizeof *u); u->op = I_CONST; u->dst = undef_reg; u->a = u->b = -1;
    Block *e = F->blocks[0]; PUSH(e->ins, e->nins, u);
    memmove(e->ins + 1, e->ins, (e->nins - 1) * sizeof *e->ins); e->ins[0] = u;
    /* place phis with a worklist over the dominance frontier */
    phis_placed = 0;
    for (int v = 0; v < nv; v++) {
        if (!is_var[v]) continue;
        char *has_phi = calloc(F->nblocks, 1), *in_work = calloc(F->nblocks, 1);
        Block **work = NULL; int nw = 0;
        for (int i = 0; i < F->nblocks; i++) for (int j = 0; j < F->blocks[i]->nins; j++)
            if (F->blocks[i]->ins[j]->dst == v && !in_work[i]) { in_work[i] = 1; PUSH(work, nw, F->blocks[i]); }
        while (nw) {
            Block *x = work[--nw];
            for (int k = 0; k < x->ndf; k++) {
                Block *y = x->df[k];
                if (has_phi[y->id]) continue;
                has_phi[y->id] = 1; phis_placed++;
                Inst *p = calloc(1, sizeof *p); p->op = I_PHI; p->dst = v; p->a = p->b = -1;
                p->nargs = y->npreds; p->args = malloc(y->npreds * sizeof(int)); p->phiblk = malloc(y->npreds * sizeof(Block *));
                for (int q = 0; q < y->npreds; q++) { p->args[q] = v; p->phiblk[q] = y->preds[q]; }
                PUSH(y->ins, y->nins, p); memmove(y->ins + 1, y->ins, (y->nins - 1) * sizeof *y->ins); y->ins[0] = p;
                if (!in_work[y->id]) { in_work[y->id] = 1; PUSH(work, nw, y); }
            }
        }
        free(has_phi); free(in_work); free(work);
    }
    stacks = calloc(nv, sizeof *stacks); nstack = calloc(nv, sizeof(int));
    rename_block(F->blocks[0]);
    free(ndefs);
}

/* ---------- copy propagation (trivial in SSA: x = copy y means x is y everywhere) ---------- */
static int *repl;
static int find(int v) { while (v >= 0 && repl[v] != v) v = repl[v]; return v; }
static void each_use(Inst *in, void (*fn)(int *)) {
    if (in->a >= 0) fn(&in->a);
    if (in->b >= 0) fn(&in->b);
    if (in->op == I_CALL || in->op == I_PHI) for (int k = 0; k < in->nargs; k++) fn(&in->args[k]);
}
static void subst(int *v) { *v = find(*v); }
static int copies_removed;
static void copy_propagate(void) {
    repl = malloc(F->nvregs * sizeof(int)); for (int v = 0; v < F->nvregs; v++) repl[v] = v;
    for (int i = 0; i < F->nblocks; i++) for (int j = 0; j < F->blocks[i]->nins; j++) {
        Inst *in = F->blocks[i]->ins[j];
        if (in->op == I_COPY) { repl[in->dst] = in->a; copies_removed++; }
    }
    for (int i = 0; i < F->nblocks; i++) for (int j = 0; j < F->blocks[i]->nins; j++) each_use(F->blocks[i]->ins[j], subst);
    free(repl);
}

/* ---------- conditional constant propagation ---------- */
enum { TOP, CONST, BOTTOM };                 /* TOP: no information yet; BOTTOM: not a constant */
typedef struct { int kind; int64_t v; } Lat;
static Lat *lat; static char *exec_block;
static int edge_exec(Block *from, Block *to) {
    if (!exec_block[from->id]) return 0;
    Inst *t = from->ins[from->nins - 1];
    if (t->op == I_JMP) return t->t == to;
    if (t->op == I_BR) {
        Lat c = lat[t->a];
        if (c.kind == CONST) return (c.v ? t->t : t->f) == to;
        return c.kind == BOTTOM && (t->t == to || t->f == to);
    }
    return 0;
}
static Lat meet(Lat a, Lat b) {
    if (a.kind == TOP) return b;
    if (b.kind == TOP) return a;
    if (a.kind == CONST && b.kind == CONST && a.v == b.v) return a;
    return (Lat){BOTTOM, 0};
}
static Lat eval(Inst *in) {
    Lat x = in->a >= 0 ? lat[in->a] : (Lat){CONST, 0}, y = in->b >= 0 ? lat[in->b] : (Lat){CONST, 0};
    switch (in->op) {
    case I_CONST: return (Lat){CONST, in->imm};
    case I_COPY: return x;
    case I_ADD: case I_SUB: case I_MUL: case I_DIV: case I_MOD:
    case I_EQ: case I_NE: case I_LT: case I_LE: case I_GT: case I_GE: case I_NEG: case I_NOT: case I_SEXT8: {
        int unary = in->op == I_NEG || in->op == I_NOT || in->op == I_SEXT8;
        if (x.kind == BOTTOM || (!unary && y.kind == BOTTOM)) {
            if (in->op == I_MUL && ((x.kind == CONST && x.v == 0) || (y.kind == CONST && y.v == 0))) return (Lat){CONST, 0};
            return (Lat){BOTTOM, 0};
        }
        if (x.kind == TOP || (!unary && y.kind == TOP)) return (Lat){TOP, 0};
        int64_t a = x.v, b = y.v;
        switch (in->op) {
        case I_ADD: return (Lat){CONST, (int64_t)((uint64_t)a + (uint64_t)b)};    /* wrap, as the hardware does */
        case I_SUB: return (Lat){CONST, (int64_t)((uint64_t)a - (uint64_t)b)};
        case I_MUL: return (Lat){CONST, (int64_t)((uint64_t)a * (uint64_t)b)};
        case I_DIV: case I_MOD:                       /* never fold a division that would trap at run time */
            if (b == 0 || (a == INT64_MIN && b == -1)) return (Lat){BOTTOM, 0};
            return (Lat){CONST, in->op == I_DIV ? a / b : a % b};
        case I_EQ: return (Lat){CONST, a == b}; case I_NE: return (Lat){CONST, a != b};
        case I_LT: return (Lat){CONST, a < b};  case I_LE: return (Lat){CONST, a <= b};
        case I_GT: return (Lat){CONST, a > b};  case I_GE: return (Lat){CONST, a >= b};
        case I_NEG: return (Lat){CONST, (int64_t)(0 - (uint64_t)a)}; case I_NOT: return (Lat){CONST, !a};
        default: return (Lat){CONST, (int8_t)a};
        }
    }
    default: return (Lat){BOTTOM, 0};          /* loads, calls, addresses, parameters: unknown */
    }
}
static int folded, branches_folded;
static void sccp(void) {
    lat = calloc(F->nvregs, sizeof *lat); exec_block = calloc(F->nblocks, 1);
    for (int i = 0; i < F->nparams; i++) lat[F->params[i]] = (Lat){BOTTOM, 0};
    exec_block[0] = 1;
    for (int changed = 1; changed;) {
        changed = 0;
        for (int i = 0; i < nrpo; i++) {
            Block *b = rpo[i];
            if (!exec_block[b->id]) {
                for (int k = 0; k < b->npreds; k++) if (edge_exec(b->preds[k], b)) { exec_block[b->id] = 1; changed = 1; break; }
                if (!exec_block[b->id]) continue;
            }
            for (int j = 0; j < b->nins; j++) {
                Inst *in = b->ins[j]; if (in->dst < 0) continue;
                Lat v;
                if (in->op == I_PHI) {                 /* meet only over edges that can actually execute */
                    v = (Lat){TOP, 0};
                    for (int k = 0; k < in->nargs; k++) if (edge_exec(in->phiblk[k], b)) v = meet(v, lat[in->args[k]]);
                } else v = eval(in);
                v = meet(lat[in->dst], v);             /* values only move down the lattice */
                if (v.kind != lat[in->dst].kind || v.v != lat[in->dst].v) { lat[in->dst] = v; changed = 1; }
            }
        }
    }
    /* rewrite: constant values become const instructions; constant branches become jumps */
    for (int i = 0; i < F->nblocks; i++) {
        Block *b = F->blocks[i]; if (!exec_block[b->id]) continue;
        for (int j = 0; j < b->nins; j++) {
            Inst *in = b->ins[j];
            if (in->dst >= 0 && lat[in->dst].kind == CONST && in->op != I_CONST) {
                in->op = I_CONST; in->imm = lat[in->dst].v; in->a = in->b = -1; in->nargs = 0; folded++;
            }
            if (in->op == I_BR && lat[in->a].kind == CONST) {
                in->t = lat[in->a].v ? in->t : in->f; in->op = I_JMP; in->a = -1; branches_folded++;
            }
        }
    }
    compute_cfg(F);
    free(lat); free(exec_block);
}

/* ---------- dead-code elimination ---------- */
static int dce_removed;
static char *live;
static void mark(int *v) { live[*v] = 1; }
static void dce(void) {
    live = calloc(F->nvregs, 1);
    for (int changed = 1; changed;) {
        changed = 0;
        for (int i = 0; i < F->nblocks; i++) for (int j = 0; j < F->blocks[i]->nins; j++) {
            Inst *in = F->blocks[i]->ins[j];
            int needed = in->dst < 0 || in->op == I_CALL || live[in->dst];       /* side effects, or a used result */
            if (!needed) continue;
            int before = 0; for (int v = 0; v < F->nvregs; v++) before += live[v];
            each_use(in, mark);
            int after = 0; for (int v = 0; v < F->nvregs; v++) after += live[v];
            if (after != before) changed = 1;
        }
    }
    for (int i = 0; i < F->nblocks; i++) {
        Block *b = F->blocks[i]; int w = 0;
        for (int j = 0; j < b->nins; j++) {
            Inst *in = b->ins[j];
            if (in->dst >= 0 && in->op != I_CALL && !live[in->dst]) { dce_removed++; continue; }
            b->ins[w++] = in;
        }
        b->nins = w;
    }
    free(live);
}

/* ---------- control-flow simplification ---------- */
static int blocks_merged, jumps_threaded;
static int only_jump(Block *b) { return b->nins == 1 && b->ins[0]->op == I_JMP; }
static int has_phis(Block *b) { return b->nins && b->ins[0]->op == I_PHI; }
static void repoint_phis(Block *x, Block *from, Block *to) {   /* x's phis: incoming edge from -> to */
    for (int j = 0; j < x->nins && x->ins[j]->op == I_PHI; j++)
        for (int k = 0; k < x->ins[j]->nargs; k++) if (x->ins[j]->phiblk[k] == from) x->ins[j]->phiblk[k] = to;
}
static int simplify_cfg(void) {
    int changed = 0;
    for (int i = 0; i < F->nblocks; i++) {
        Block *b = F->blocks[i]; Inst *t = b->ins[b->nins - 1];
        /* thread: a branch to a block that only jumps on can go straight to the final target */
        Block **targets[2] = {&t->t, t->op == I_BR ? &t->f : NULL};
        for (int k = 0; k < 2; k++) {
            if (!targets[k] || !*targets[k]) continue;
            Block *e = *targets[k];
            if (e == b || !only_jump(e) || e->ins[0]->t == e) continue;
            Block *x = e->ins[0]->t;
            if (has_phis(x) && e->npreds != 1) continue;          /* would need one phi input per path */
            int already = 0; for (int q = 0; q < x->npreds; q++) already |= x->preds[q] == b;
            if (has_phis(x) && already) continue;
            if (has_phis(x)) repoint_phis(x, e, b);
            *targets[k] = x; jumps_threaded++; changed = 1; compute_cfg(F);
        }
        if (t->op == I_BR && t->t == t->f) { t->op = I_JMP; t->a = -1; changed = 1; compute_cfg(F); }
        /* merge: b jumps to c and is c's only predecessor, so c's code can simply follow b's */
        if (t->op == I_JMP && t->t != b && t->t != F->blocks[0] && t->t->npreds == 1) {
            Block *c = t->t;
            b->nins--;                                              /* drop the jmp */
            for (int j = 0; j < c->nins; j++) {
                Inst *in = c->ins[j];
                if (in->op == I_PHI) { in->op = I_COPY; in->a = in->args[0]; in->nargs = 0; }   /* one input: a copy */
                PUSH(b->ins, b->nins, in);
            }
            for (int s2 = 0; s2 < c->nsuccs; s2++) repoint_phis(c->succs[s2], c, b);
            c->nins = 0; { Inst *r = calloc(1, sizeof *r); r->op = I_RET; r->dst = r->a = r->b = -1; PUSH(c->ins, c->nins, r); }
            blocks_merged++; changed = 1; compute_cfg(F);
            i--;                                                    /* look at b again */
        }
    }
    return changed;
}

static int count(void) { int n = 0; for (int i = 0; i < F->nblocks; i++) n += F->blocks[i]->nins; return n; }

void optimize(IFunc *f, int level, FILE *log) {
    F = f;
    int before = count(), blocks = f->nblocks;
    remove_unreachable(); dominators();
    to_ssa();
    if (log) fprintf(log, "%s: %d blocks -> %d reachable; %d phis placed", f->name, blocks, f->nblocks, phis_placed);
    copies_removed = folded = branches_folded = dce_removed = blocks_merged = jumps_threaded = 0;
    if (level >= 1) {
        copy_propagate();
        sccp(); remove_unreachable(); dominators();
        dce();
        while (simplify_cfg()) { remove_unreachable(); copy_propagate(); dce(); }
        remove_unreachable(); dominators();
    }
    if (log) fprintf(log, "; %d copies propagated, %d values folded, %d branches folded, %d instructions deleted,"
                     " %d jumps threaded, %d blocks merged; %d -> %d instructions in %d blocks\n",
                     copies_removed, folded, branches_folded, dce_removed, jumps_threaded, blocks_merged, before, count(), f->nblocks);
}
