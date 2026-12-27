/* rc.c - Lab 1: reference counting.
   Every object counts the references to it, from fields and from roots.  A store increments the count of
   the new target and decrements the count of the old one; an object whose count reaches zero is freed at
   once, and the references it held are released in turn.  There is no tracing and no pause to collect. */
#include <stdlib.h>
#include "rt.h"

#define RC(o) ((o)->meta)
static Obj **work; static size_t nwork, capwork;   /* objects whose count reached zero, still to free */
static uint64_t biggest;                            /* the most objects freed by a single decrement */

const char *gc_name(void) { return "rc"; }
void gc_init(size_t heap) { (void)heap; }

Obj *gc_new(uint32_t n) {
    Obj *o = calloc(1, OBJ_BYTES(n));
    if (!o) { perror("calloc"); exit(1); }
    o->n = n; RC(o) = 0;
    gcs.allocs++; gcs.alloc_bytes += OBJ_BYTES(n); rt_hold(OBJ_BYTES(n));
    return o;
}

static void inc(Val v) { if (IS_PTR(v)) RC(PTR(v))++; }
static void dec(Val v) {
    if (!IS_PTR(v) || --RC(PTR(v)) != 0) return;
    if (nwork == capwork) work = realloc(work, (capwork = capwork ? 2 * capwork : 1024) * sizeof *work);
    work[nwork++] = PTR(v);
    uint64_t before = gcs.freed;
    while (nwork) {                                 /* free iteratively: a long list must not overflow the C stack */
        Obj *o = work[--nwork];
        for (uint32_t i = 0; i < o->n; i++) {
            Val c = o->f[i];
            if (IS_PTR(c) && --RC(PTR(c)) == 0) {
                if (nwork == capwork) work = realloc(work, (capwork *= 2) * sizeof *work);
                work[nwork++] = PTR(c);
            }
        }
        gcs.freed++; gcs.freed_bytes += OBJ_BYTES(o->n); rt_hold(-(int64_t)OBJ_BYTES(o->n));
        free(o);
    }
    if (gcs.freed - before > biggest) biggest = gcs.freed - before;
}

void gc_set(Obj *o, uint32_t i, Val v) { inc(v); Val old = o->f[i]; o->f[i] = v; dec(old); }
void gc_root_set(Val *r, Val v) { inc(v); Val old = *r; *r = v; dec(old); }
void gc_collect(void) {}
void gc_stats(FILE *out) {
    char extra[96]; snprintf(extra, sizeof extra, "freed %llu objects, at most %llu by one store",
                             (unsigned long long)gcs.freed, (unsigned long long)biggest);
    rt_print_stats(out, extra);
}
