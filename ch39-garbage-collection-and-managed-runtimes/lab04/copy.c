/* copy.c - Lab 4: a semi-space copying collector with Cheney's algorithm (C. J. Cheney, "A Nonrecursive
   List Compacting Algorithm", CACM 13(11), 1970).
   Allocation bumps a pointer through from-space.  When it is full, the collector copies every object
   reachable from the roots into to-space, leaving a forwarding pointer (in `aux`) in each old copy, and then
   swaps the spaces.  To-space itself is the work queue: `scan` chases `free` until every copied object's
   fields have been forwarded, so no stack and no recursion are needed.  Garbage is never touched.
   Each space starts at the heap budget; when more than half of a space survives, the next to-space is
   made twice as large. */
#include <stdlib.h>
#include <string.h>
#include "rt.h"

static char *from, *to, *top, *limit;
static size_t from_size, to_size, want;
static uint64_t copied_total, copied_bytes_total;

const char *gc_name(void) { return "copying"; }
void gc_init(size_t heap) {
    from_size = to_size = want = heap;
    from = malloc(from_size); to = malloc(to_size);
    if (!from || !to) { perror("malloc"); exit(1); }
    top = from; limit = from + from_size;
}

static char *free_ptr;
static Val forward(Val v) {
    if (!IS_PTR(v)) return v;
    Obj *o = PTR(v);
    if (o->aux) return VAL(o->aux);                /* already copied: follow the forwarding pointer */
    size_t sz = OBJ_BYTES(o->n);
    Obj *c = (Obj *)free_ptr; free_ptr += sz;
    memcpy(c, o, sz); c->aux = NULL;
    o->aux = c;
    copied_total++; copied_bytes_total += sz;
    return VAL(c);
}

void gc_collect(void) {
    double t0 = rt_now_ms();
    if (to_size != want) { free(to); to = malloc(to_size = want); if (!to) { perror("malloc"); exit(1); } }
    free_ptr = to;
    char *scan = to;
    for (int i = 0; i < rt_nroots; i++) *rt_roots[i] = forward(*rt_roots[i]);
    while (scan < free_ptr) {                      /* Cheney: to-space is the queue */
        Obj *o = (Obj *)scan;
        for (uint32_t i = 0; i < o->n; i++) o->f[i] = forward(o->f[i]);
        scan += OBJ_BYTES(o->n);
    }
    size_t used = free_ptr - to, before = top - from;
    gcs.freed_bytes += before - used;
    gcs.live_bytes = used;
    char *t = from; from = to; to = t;
    size_t s = from_size; from_size = to_size; to_size = s;
    top = free_ptr; limit = from + from_size;
#ifdef POISON
    memset(to, 0xAB, to_size);                     /* Lab 12: any pointer left into the old space now reads garbage */
#endif
    if (used > from_size / 2) want = 2 * from_size;  /* too full: grow the next to-space */
    rt_pause(t0);
}

Obj *gc_new(uint32_t n) {
    size_t sz = OBJ_BYTES(n);
    if (top + sz > limit) {
        gc_collect();
        if (top + sz > limit) {                    /* still no room: collect again into a bigger space */
            want = 2 * (from_size > sz ? from_size : sz); gc_collect();
        }
    }
    Obj *o = (Obj *)top; top += sz;
    memset(o, 0, sz); o->n = n;
    gcs.allocs++; gcs.alloc_bytes += sz; rt_hold(sz);
    return o;
}
void gc_set(Obj *o, uint32_t i, Val v) { o->f[i] = v; }
void gc_root_set(Val *r, Val v) { *r = v; }
void gc_stats(FILE *out) {
    char extra[96]; snprintf(extra, sizeof extra, "objects copied %llu (%.1f MB), space now %.0f MB x 2",
                             (unsigned long long)copied_total, copied_bytes_total / 1048576.0, from_size / 1048576.0);
    rt_print_stats(out, extra);
}
