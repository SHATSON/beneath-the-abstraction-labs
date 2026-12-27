/* stress.c - Lab 12: a stress harness that checks the heap after every collection.
       ./stress-<collector> [operations] [seed]
   A random mutator allocates objects, links them, unlinks them and drops roots, on a heap so small that
   the collector runs every few dozen allocations.  Alongside the real heap it keeps an oracle: for every
   object, identified by the number stored in its field 0, the identities of its three children, and for
   every root the identity it holds.  After every collection the harness walks the real heap from the roots
   and checks that it is exactly the oracle's graph: the same objects, with the same identities, the same
   edges, and well-formed headers.  A collector that frees or loses a live object, forwards a pointer wrongly
   or forgets to update one fails the check (or, with AddressSanitizer, crashes at the first bad access). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt.h"

#define NROOTS 64
#define KIDS 3                                     /* fields 1..3 are pointers; field 0 is the identity */
static int (*kids)[KIDS];                          /* oracle: kids[id][j] = id of child j, or -1 */
static int root_id[NROOTS];                        /* oracle: id held by each root, or -1 */
static int nids, maxids;
static unsigned *seen; static unsigned epoch;
static uint64_t rng;
static uint64_t next_rand(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }
static Val roots[NROOTS];
static long checks, objects_checked;

static void fail(const char *what, int id, long op) {
    printf("HEAP CHECK FAILED after operation %ld: %s (object %d)\n", op, what, id);
    gc_stats(stdout);
    exit(2);
}
/* walk the real heap from v, which the oracle says is object `id`, comparing as we go */
static void check_obj(Val v, int id, long op) {
    if (id < 0) { if (v != NIL) fail("field should be NIL", id, op); return; }
    if (!IS_PTR(v)) fail("pointer expected", id, op);
    Obj *o = PTR(v);
    if (o->n != 1 + KIDS) fail("bad header (field count)", id, op);
    if (!IS_INT(o->f[0]) || TO_INT(o->f[0]) != id) fail("wrong object: identity does not match", id, op);
    if (seen[id] == epoch) return;
    seen[id] = epoch; objects_checked++;
    for (int j = 0; j < KIDS; j++) check_obj(o->f[1 + j], kids[id][j], op);
}
static void check_heap(long op) {
    epoch++; checks++;
    for (int r = 0; r < NROOTS; r++) check_obj(roots[r], root_id[r], op);
}

/* a random object reachable from a random root, by a short random walk: the object is left in the root
   *tmp, and its oracle id is returned, or -1 if the chosen root is empty */
static int pick(Val *tmp) {
    int r = next_rand() % NROOTS;
    if (root_id[r] < 0) return -1;
    SETR(*tmp, roots[r]); int id = root_id[r];
    for (int steps = next_rand() % 4; steps > 0; steps--) {
        int j = next_rand() % KIDS;
        if (kids[id][j] < 0) break;
        SETR(*tmp, P(*tmp)->f[1 + j]); id = kids[id][j];
    }
    return id;
}

int main(int argc, char **argv) {
    long ops = argc > 1 ? atol(argv[1]) : 200000;
    rng = argc > 2 ? strtoull(argv[2], NULL, 10) : 1;
    size_t heap = getenv("HEAP_KB") ? strtoul(getenv("HEAP_KB"), NULL, 10) << 10 : 64 << 10;
    maxids = ops + 1;
    kids = malloc(sizeof *kids * maxids); seen = calloc(maxids, sizeof *seen);
    gc_init(heap);
    for (int r = 0; r < NROOTS; r++) { roots[r] = NIL; rt_roots[rt_nroots++] = &roots[r]; root_id[r] = -1; }
    ROOT(a); ROOT(b);
    uint64_t last = 0;
    for (long op = 0; op < ops; op++) {
        int kind = next_rand() % 10;
        if (kind < 5) {                            /* allocate a new object, into a root or as a child */
            int id = nids++;
            SETR(b, VAL(gc_new(1 + KIDS))); gc_set(P(b), 0, INT(id));
            for (int j = 0; j < KIDS; j++) kids[id][j] = -1;
            int pa = (next_rand() & 1) ? pick(&a) : -1;
            if (pa >= 0) { int j = next_rand() % KIDS; gc_set(P(a), 1 + j, b); kids[pa][j] = id; }
            else { int r = next_rand() % NROOTS; SETR(roots[r], b); root_id[r] = id; }
        } else if (kind < 9) {                     /* point a field of one live object at another, or at NIL */
            int pa = pick(&a); if (pa < 0) continue;
            int j = next_rand() % KIDS;
            int pb = (next_rand() % 8) ? pick(&b) : -1;
            gc_set(P(a), 1 + j, pb >= 0 ? b : NIL); kids[pa][j] = pb;
        } else if (next_rand() & 1) {              /* drop a root */
            int r = next_rand() % NROOTS; SETR(roots[r], NIL); root_id[r] = -1;
        } else {                                   /* copy one root into another */
            int r = next_rand() % NROOTS, s = next_rand() % NROOTS;
            SETR(roots[s], roots[r]); root_id[s] = root_id[r];
        }
        SETR(a, NIL); SETR(b, NIL);
        if (gcs.collections != last || op % 1000 == 0) { last = gcs.collections; check_heap(op); }
    }
    gc_collect(); check_heap(ops);
    printf("%s: %ld operations, %d objects allocated, %llu collections, %ld heap checks (%ld objects checked): all passed\n",
           gc_name(), ops, nids, (unsigned long long)gcs.collections, checks, objects_checked);
    return 0;
}
