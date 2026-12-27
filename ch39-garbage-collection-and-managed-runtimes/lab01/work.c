/* work.c - the mutator: workloads that every collector in this chapter must survive.
       ./prog trees [heap_mb]   binary trees in the style of Boehm and Ellis's GCBench: a long-lived tree
                                and array, and many short-lived trees of growing depth
       ./prog rings [heap_mb]   20,000 rings of 50 objects each, every one garbage as soon as it is built:
                                cyclic garbage, which reference counting alone cannot free
       ./prog frag [heap_mb]    2 million objects of mixed sizes with random lifetimes, then one 4 MB object
   It prints a checksum that must be the same under every collector, and the collector's statistics. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rt.h"

/* a complete binary tree of the given depth, built bottom-up, stored in the root *out; 2 fields a node */
static void make_tree(int depth, Val *out) {
    ROOT(l); ROOT(r); ROOT(n);
    SETR(n, VAL(gc_new(2)));
    if (depth > 0) {
        make_tree(depth - 1, &l);
        make_tree(depth - 1, &r);
        gc_set(P(n), 0, l);
        gc_set(P(n), 1, r);
    }
    SETR(*out, n);
    UNROOT(3);
}

/* the same tree built top-down: a parent is linked to its children as they are made */
static void populate(int depth, Val node) {
    if (depth <= 0) return;
    ROOT(nd); ROOT(c);
    SETR(nd, node);
    SETR(c, VAL(gc_new(2))); gc_set(P(nd), 0, c);
    SETR(c, VAL(gc_new(2))); gc_set(P(nd), 1, c);
    populate(depth - 1, P(nd)->f[0]);
    populate(depth - 1, P(nd)->f[1]);
    UNROOT(2);
}

static long count(Val t) {
    if (!IS_PTR(t)) return 0;
    long k = 1;
    for (uint32_t i = 0; i < P(t)->n; i++) k += count(P(t)->f[i]);
    return k;
}

static long trees(void) {
    long check = 0;
    ROOT(longlived); ROOT(array); ROOT(t);
    SETR(longlived, VAL(gc_new(2)));
    populate(16, longlived);                       /* 131,071 nodes that live for the whole run */
    SETR(array, VAL(gc_new(50000)));
    for (int i = 0; i < 50000; i++) gc_set(P(array), i, INT(i));
    for (int d = 4; d <= 16; d += 4) {
        int iters = 1 << (19 - d);
        for (int k = 0; k < iters; k++) {
            SETR(t, VAL(gc_new(2))); populate(d, t);
            check += count(t);
            make_tree(d, &t);
            check += count(t);
            SETR(t, NIL);
        }
    }
    check += count(longlived);
    for (int i = 0; i < 50000; i += 4999) check += TO_INT(P(array)->f[i]);
    UNROOT(3);
    return check;
}

static long rings(void) {
    long check = 0;
    ROOT(first); ROOT(prev); ROOT(cur);
    for (int r = 0; r < 20000; r++) {
        SETR(first, VAL(gc_new(2))); gc_set(P(first), 1, INT(r));
        SETR(prev, first);
        for (int k = 1; k < 50; k++) {
            SETR(cur, VAL(gc_new(2)));
            gc_set(P(cur), 1, INT(k));
            gc_set(P(prev), 0, cur);
            SETR(prev, cur);
        }
        gc_set(P(prev), 0, first);                 /* close the ring: now it is a cycle */
        Val v = first; int len = 0;
        do { check += TO_INT(P(v)->f[1]); v = P(v)->f[0]; len++; } while (v != first);
        check += len;
        SETR(first, NIL); SETR(prev, NIL); SETR(cur, NIL);   /* the ring is garbage from here on */
    }
    UNROOT(3);
    return check;
}

/* objects of mixed sizes with random lifetimes: each new object replaces a random one of 20,000 kept */
static uint64_t rng = 0x9e3779b97f4a7c15ull;
static uint64_t next_rand(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }
static long frag(void) {
    long check = 0;
    ROOT(keep); ROOT(o);
    SETR(keep, VAL(gc_new(20000)));
    for (int i = 0; i < 2000000; i++) {
        uint32_t n = next_rand() % 100 == 0 ? 1000 : 2 + next_rand() % 30;   /* 1% are 8 KB, the rest 32-264 bytes */
        SETR(o, VAL(gc_new(n)));
        gc_set(P(o), 0, INT(i));
        gc_set(P(keep), next_rand() % 20000, o);
    }
    for (int i = 0; i < 20000; i++) if (IS_PTR(P(keep)->f[i])) check += TO_INT(P(P(keep)->f[i])->f[0]) % 1000;
    printf("frag: now one object of 4 MB\n"); fflush(stdout);
    SETR(o, VAL(gc_new(512 * 1024)));              /* needs 4 MB in one piece */
    check += P(o)->n;
    UNROOT(2);
    return check;
}

int main(int argc, char **argv) {
    const char *w = argc > 1 ? argv[1] : "trees";
    size_t mb = argc > 2 ? strtoul(argv[2], NULL, 10) : 64;
    gc_init(mb << 20);
    double t0 = rt_now_ms();
    long check = !strcmp(w, "rings") ? rings() : !strcmp(w, "frag") ? frag() : trees();
    double t1 = rt_now_ms();
    printf("%s: checksum %ld, %.0f ms\n", w, check, t1 - t0);
    rt_frozen = 1;                                 /* a final collection, not counted: what is still held now? */
    gc_collect();
    gc_stats(stdout);
    return 0;
}
