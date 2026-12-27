/* rccycle.c - Lab 2: reference counting plus a cycle collector by trial deletion
   (the synchronous algorithm of Bacon and Rajan, "Concurrent Cycle Collection in Reference Counted
   Systems", ECOOP 2001).  A decrement that leaves a count above zero might have cut the last external
   reference to a cycle, so the object becomes a candidate root (purple).  When enough candidates have
   piled up, the collector:
     1. mark gray: from each candidate, subtract the counts due to references inside the subgraph;
     2. scan: an object whose count is still above zero is referenced from outside, so it and everything it
        reaches are live again (black); anything left at zero is garbage (white);
     3. collect white: free the white objects.
   Counts: low 28 bits of meta; colour: bits 28-29; "in the candidate buffer": bit 31. */
#include <stdlib.h>
#include "rt.h"

enum { BLACK = 0, GRAY = 1, WHITE = 2, PURPLE = 3 };
#define RCMASK   0x0fffffffu
#define RC(o)    ((o)->meta & RCMASK)
#define COLOR(o) (((o)->meta >> 28) & 3)
#define BUFFERED(o) ((o)->meta >> 31)
static void set_rc(Obj *o, uint32_t c)    { o->meta = (o->meta & ~RCMASK) | c; }
static void set_color(Obj *o, uint32_t c) { o->meta = (o->meta & ~(3u << 28)) | (c << 28); }
static void set_buffered(Obj *o, int b)   { o->meta = (o->meta & 0x7fffffffu) | ((uint32_t)b << 31); }

#define CANDIDATES 10000
static Obj **roots; static size_t nroots_c, caproots;    /* the candidate buffer */
static uint64_t cycles_freed, candidates_seen;

const char *gc_name(void) { return "rc+cycles"; }
void gc_init(size_t heap) { (void)heap; }

Obj *gc_new(uint32_t n) {
    Obj *o = calloc(1, OBJ_BYTES(n));
    if (!o) { perror("calloc"); exit(1); }
    o->n = n;
    gcs.allocs++; gcs.alloc_bytes += OBJ_BYTES(n); rt_hold(OBJ_BYTES(n));
    return o;
}
static void release_memory(Obj *o) {
    gcs.freed++; gcs.freed_bytes += OBJ_BYTES(o->n); rt_hold(-(int64_t)OBJ_BYTES(o->n));
    free(o);
}

static void collect_cycles(void);
static void dec(Val v);
static void release(Obj *o) {                   /* count reached zero */
    for (uint32_t i = 0; i < o->n; i++) dec(o->f[i]);
    set_color(o, BLACK);
    if (!BUFFERED(o)) release_memory(o);        /* a buffered object is freed when the buffer is drained */
}
static void possible_root(Obj *o) {
    if (COLOR(o) == PURPLE) return;
    set_color(o, PURPLE);
    if (!BUFFERED(o)) {
        set_buffered(o, 1); candidates_seen++;
        if (nroots_c == caproots) roots = realloc(roots, (caproots = caproots ? 2 * caproots : 1024) * sizeof *roots);
        roots[nroots_c++] = o;
        if (nroots_c >= CANDIDATES) collect_cycles();
    }
}
static void inc(Val v) { if (IS_PTR(v)) { Obj *o = PTR(v); set_rc(o, RC(o) + 1); set_color(o, BLACK); } }
static void dec(Val v) {
    if (!IS_PTR(v)) return;
    Obj *o = PTR(v);
    set_rc(o, RC(o) - 1);
    if (RC(o) == 0) release(o); else possible_root(o);
}

static void mark_gray(Obj *o) {
    if (COLOR(o) == GRAY) return;
    set_color(o, GRAY);
    for (uint32_t i = 0; i < o->n; i++)
        if (IS_PTR(o->f[i])) { Obj *c = PTR(o->f[i]); set_rc(c, RC(c) - 1); mark_gray(c); }
}
static void scan_black(Obj *o) {
    set_color(o, BLACK);
    for (uint32_t i = 0; i < o->n; i++)
        if (IS_PTR(o->f[i])) { Obj *c = PTR(o->f[i]); set_rc(c, RC(c) + 1); if (COLOR(c) != BLACK) scan_black(c); }
}
static void scan(Obj *o) {
    if (COLOR(o) != GRAY) return;
    if (RC(o) > 0) { scan_black(o); return; }
    set_color(o, WHITE);
    for (uint32_t i = 0; i < o->n; i++) if (IS_PTR(o->f[i])) scan(PTR(o->f[i]));
}
static Obj **garbage; static size_t ngarbage, capgarbage;
static void collect_white(Obj *o) {             /* gather the white objects; they are freed afterwards, */
    if (COLOR(o) != WHITE || BUFFERED(o)) return;  /* since a later candidate may still reach this one */
    set_color(o, BLACK);
    if (ngarbage == capgarbage) garbage = realloc(garbage, (capgarbage = capgarbage ? 2 * capgarbage : 1024) * sizeof *garbage);
    garbage[ngarbage++] = o;
    for (uint32_t i = 0; i < o->n; i++) if (IS_PTR(o->f[i])) collect_white(PTR(o->f[i]));
}

static void collect_cycles(void) {
    double t0 = rt_now_ms();
    size_t k = 0;
    for (size_t i = 0; i < nroots_c; i++) {      /* mark roots */
        Obj *o = roots[i];
        if (COLOR(o) == PURPLE && RC(o) > 0) { mark_gray(o); roots[k++] = o; }
        else { set_buffered(o, 0); if (COLOR(o) == BLACK && RC(o) == 0) release_memory(o); }
    }
    nroots_c = k;
    for (size_t i = 0; i < nroots_c; i++) scan(roots[i]);
    for (size_t i = 0; i < nroots_c; i++) { set_buffered(roots[i], 0); collect_white(roots[i]); }
    nroots_c = 0;
    for (size_t i = 0; i < ngarbage; i++) { cycles_freed++; release_memory(garbage[i]); }
    ngarbage = 0;
    rt_pause(t0);
}

void gc_set(Obj *o, uint32_t i, Val v) { inc(v); Val old = o->f[i]; o->f[i] = v; dec(old); }
void gc_root_set(Val *r, Val v) { inc(v); Val old = *r; *r = v; dec(old); }
void gc_collect(void) { collect_cycles(); }
void gc_stats(FILE *out) {
    char extra[128]; snprintf(extra, sizeof extra, "candidates buffered %llu, objects freed by the cycle collector %llu",
                              (unsigned long long)candidates_seen, (unsigned long long)cycles_freed);
    rt_print_stats(out, extra);
}
