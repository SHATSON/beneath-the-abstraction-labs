/* ms.c - Lab 3: a precise, stop-the-world mark-sweep collector.
   Objects come from malloc and are chained through `aux` into a list of every object.  When the bytes held
   pass a threshold, the collector marks everything reachable from the roots (with an explicit stack, so deep
   structures cannot overflow the C stack), then sweeps the list, freeing every unmarked object.  The next
   threshold is twice what survived, but never less than the heap budget given to gc_init. */
#include <stdlib.h>
#include "rt.h"

#define MARKED(o) ((o)->meta & 1)
static Obj *all;                                   /* every object, through aux */
static size_t budget, next_gc;
static Obj **stack; static size_t sp, cap;
static uint64_t marked_total;

const char *gc_name(void) { return "mark-sweep"; }
void gc_init(size_t heap) { budget = next_gc = heap; }

static void push(Val v) {
    if (!IS_PTR(v) || MARKED(PTR(v))) return;
    PTR(v)->meta |= 1;                             /* mark when pushed, so nothing is pushed twice */
    if (sp == cap) stack = realloc(stack, (cap = cap ? 2 * cap : 4096) * sizeof *stack);
    stack[sp++] = PTR(v);
}

void gc_collect(void) {
    double t0 = rt_now_ms();
    for (int i = 0; i < rt_nroots; i++) push(*rt_roots[i]);
    while (sp) {
        Obj *o = stack[--sp]; marked_total++;
        for (uint32_t i = 0; i < o->n; i++) push(o->f[i]);
    }
    Obj **link = &all;
    while (*link) {
        Obj *o = *link;
        if (MARKED(o)) { o->meta &= ~1u; link = &o->aux; }
        else {
            *link = o->aux;
            gcs.freed++; gcs.freed_bytes += OBJ_BYTES(o->n); rt_hold(-(int64_t)OBJ_BYTES(o->n));
            free(o);
        }
    }
    next_gc = 2 * gcs.live_bytes > budget ? 2 * gcs.live_bytes : budget;
    rt_pause(t0);
}

Obj *gc_new(uint32_t n) {
    if (gcs.live_bytes + OBJ_BYTES(n) > next_gc) gc_collect();
    Obj *o = calloc(1, OBJ_BYTES(n));
    if (!o) { perror("calloc"); exit(1); }
    o->n = n; o->aux = all; all = o;
    gcs.allocs++; gcs.alloc_bytes += OBJ_BYTES(n); rt_hold(OBJ_BYTES(n));
    return o;
}
void gc_set(Obj *o, uint32_t i, Val v) { o->f[i] = v; }
void gc_root_set(Val *r, Val v) { *r = v; }
void gc_stats(FILE *out) {
    char extra[64]; snprintf(extra, sizeof extra, "objects marked %llu", (unsigned long long)marked_total);
    rt_print_stats(out, extra);
}
