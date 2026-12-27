/* minitrace.c - ring registration and the consumer that drains every ring into a binary file. */
#include <stdio.h>
#include <stdlib.h>
#include "minitrace.h"
struct ring *_Atomic rings[MAX_THREADS];   /* published with release, read with acquire */
_Atomic int nrings;
_Thread_local struct ring *my_ring;

struct ring *mt_register(void) {                 /* called once by each traced thread */
    struct ring *r = aligned_alloc(64, sizeof *r);
    atomic_init(&r->head, 0); atomic_init(&r->tail, 0); r->dropped = 0; r->next_seq = 0;
    int i = atomic_fetch_add(&nrings, 1);
    r->index = i; my_ring = r;
    atomic_store_explicit(&rings[i], r, memory_order_release);   /* publish only a fully built ring */
    return r;
}

/* Copy whatever is published in each ring to the file, then hand the slots back. */
uint64_t mt_drain(FILE *out) {
    uint64_t n = 0;
    for (int i = 0; i < atomic_load(&nrings); i++) {
        struct ring *r = atomic_load_explicit(&rings[i], memory_order_acquire);
        if (!r) continue;                        /* counted but not yet published: next time */
        uint64_t t = atomic_load_explicit(&r->tail, memory_order_relaxed);
        uint64_t h = atomic_load_explicit(&r->head, memory_order_acquire);   /* see the filled slots */
        while (t < h) {                          /* at most two contiguous pieces of the ring */
            uint64_t idx = t & (RING_EVENTS - 1), run = RING_EVENTS - idx;
            if (run > h - t) run = h - t;
            fwrite(&r->ev[idx], sizeof(struct event), run, out);
            t += run; n += run;
        }
        atomic_store_explicit(&r->tail, t, memory_order_release);           /* slots may be reused */
    }
    return n;
}
