/* bpsim.c - replay a branch trace through several classic branch predictors.
 * Trace format, one branch per line: <pc in hex> <taken 0/1> <backward 0/1> */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { uint32_t pc; uint8_t taken, backward; } br_t;

/* Each predictor: predict(pc, backward) then update(pc, taken). */
typedef struct predictor {
    const char *name;
    int  (*predict)(struct predictor *, uint32_t pc, int backward);
    void (*update)(struct predictor *, uint32_t pc, int taken);
    uint8_t  *table;           /* 2-bit saturating counters (0,1 = not taken; 2,3 = taken) */
    uint8_t  *chooser;         /* tournament only */
    uint8_t  *table2;          /* tournament only: the bimodal half */
    unsigned bits;             /* log2(table entries) */
    uint32_t history;          /* global history: last outcomes, newest in bit 0 */
} pred_t;

static int  never_taken(pred_t *p, uint32_t pc, int b) { (void)p; (void)pc; (void)b; return 0; }
static int  btfn(pred_t *p, uint32_t pc, int b) { (void)p; (void)pc; return b; }  /* loops! */
static void no_update(pred_t *p, uint32_t pc, int t) { (void)p; (void)pc; (void)t; }

static void bump(uint8_t *c, int taken) { if (taken) { if (*c < 3) (*c)++; } else if (*c > 0) (*c)--; }

/* Bimodal: one 2-bit counter per branch address (pc / 4, low bits). */
static unsigned bi_index(pred_t *p, uint32_t pc) { return (pc >> 2) & ((1u << p->bits) - 1); }
static int  bimodal(pred_t *p, uint32_t pc, int b) { (void)b; return p->table[bi_index(p, pc)] >= 2; }
static void bimodal_up(pred_t *p, uint32_t pc, int t) { bump(&p->table[bi_index(p, pc)], t); }

/* gshare: the counter is chosen by pc XOR recent global history, so the same branch can
 * have different predictions depending on how the program got there. */
static unsigned gs_index(pred_t *p, uint32_t pc)
{
    return ((pc >> 2) ^ p->history) & ((1u << p->bits) - 1);
}
static int  gshare(pred_t *p, uint32_t pc, int b) { (void)b; return p->table[gs_index(p, pc)] >= 2; }
static void gshare_up(pred_t *p, uint32_t pc, int t)
{
    bump(&p->table[gs_index(p, pc)], t);
    p->history = (p->history << 1) | (uint32_t)t;
}

/* Tournament (as in the Alpha 21264): a chooser learns, per branch, whether bimodal or
 * gshare has been more accurate, and uses that one. */
static int tourn(pred_t *p, uint32_t pc, int b)
{
    (void)b;
    unsigned i = bi_index(p, pc);
    return p->chooser[i] >= 2 ? p->table[gs_index(p, pc)] >= 2 : p->table2[i] >= 2;
}
static void tourn_up(pred_t *p, uint32_t pc, int t)
{
    unsigned i = bi_index(p, pc), g = gs_index(p, pc);
    int gs_ok = (p->table[g] >= 2) == t, bi_ok = (p->table2[i] >= 2) == t;
    if (gs_ok != bi_ok) bump(&p->chooser[i], gs_ok);      /* move toward the one that was right */
    bump(&p->table[g], t);
    bump(&p->table2[i], t);
    p->history = (p->history << 1) | (uint32_t)t;
}

static pred_t make(const char *name, int (*pr)(pred_t *, uint32_t, int),
                   void (*up)(pred_t *, uint32_t, int), unsigned bits)
{
    pred_t p = { name, pr, up, NULL, NULL, NULL, bits, 0 };
    size_t n = (size_t)1 << bits;
    p.table = malloc(n); p.table2 = malloc(n); p.chooser = malloc(n);
    for (size_t i = 0; i < n; i++) { p.table[i] = 1; p.table2[i] = 1; p.chooser[i] = 1; }  /* weakly not taken */
    return p;
}

int main(int argc, char **argv)
{
    FILE *f = fopen(argc > 1 ? argv[1] : "branches.txt", "r");
    if (!f) { perror("trace"); return 1; }
    size_t n = 0, cap = 1 << 16;
    br_t *tr = malloc(cap * sizeof *tr);
    unsigned pc, t, b;
    while (fscanf(f, "%x %u %u", &pc, &t, &b) == 3) {
        if (n == cap) tr = realloc(tr, (cap *= 2) * sizeof *tr);
        tr[n++] = (br_t){ pc, (uint8_t)t, (uint8_t)b };
    }
    printf("%zu branches\n\n%-28s %12s %10s\n", n, "predictor", "mispredicts", "accuracy");

    pred_t ps[] = {
        make("always not taken",         never_taken, no_update, 0),
        make("backward taken (BTFN)",    btfn,        no_update, 0),
        make("bimodal, 16 counters",     bimodal,     bimodal_up, 4),
        make("bimodal, 1024 counters",   bimodal,     bimodal_up, 10),
        make("gshare, 1024 counters",    gshare,      gshare_up, 10),
        make("gshare, 16384 counters",   gshare,      gshare_up, 14),
        make("tournament, 1024 each",    tourn,       tourn_up, 10),
    };
    for (unsigned k = 0; k < sizeof ps / sizeof ps[0]; k++) {
        size_t miss = 0;
        for (size_t i = 0; i < n; i++) {
            if (ps[k].predict(&ps[k], tr[i].pc, tr[i].backward) != tr[i].taken) miss++;
            ps[k].update(&ps[k], tr[i].pc, tr[i].taken);
        }
        printf("%-28s %12zu %9.2f%%\n", ps[k].name, miss, 100.0 * (n - miss) / n);
    }
    return 0;
}
