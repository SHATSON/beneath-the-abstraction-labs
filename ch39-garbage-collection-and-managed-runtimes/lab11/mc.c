/* mc.c - Lab 11: mark-compact ("Lisp 2" sliding compaction) over one contiguous heap of fixed size.
   Allocation bumps a pointer.  When the heap is full, the collector marks the live objects, then makes three
   passes over the heap in address order:
     1. compute: give each live object its new address, the sum of the sizes of the live objects before it,
        and store it in `aux`;
     2. update: rewrite every root and every field of every live object to the new address of its target;
     3. slide: move each live object down to its new address (memmove: the ranges may overlap).
   Live objects end up packed at the bottom in their original order, and all free space is one block. */
#include <stdlib.h>
#include <string.h>
#include "rt.h"

#define MARKED 1u
static char *heap, *top, *heap_end;
static Obj **stack; static size_t sp, cap;
static uint64_t moved;

const char *gc_name(void) { return "mark-compact"; }
void gc_init(size_t bytes) {
    heap = top = malloc(bytes); heap_end = heap + bytes;
    if (!heap) { perror("malloc"); exit(1); }
}
static void push(Val v) {
    if (!IS_PTR(v) || (PTR(v)->meta & MARKED)) return;
    PTR(v)->meta |= MARKED;
    if (sp == cap) stack = realloc(stack, (cap = cap ? 2 * cap : 4096) * sizeof *stack);
    stack[sp++] = PTR(v);
}
static Val fwd(Val v) { return IS_PTR(v) ? VAL(PTR(v)->aux) : v; }

void gc_collect(void) {
    double t0 = rt_now_ms();
    for (int i = 0; i < rt_nroots; i++) push(*rt_roots[i]);
    while (sp) { Obj *o = stack[--sp]; for (uint32_t i = 0; i < o->n; i++) push(o->f[i]); }
    char *to = heap;                               /* 1. compute new addresses */
    for (char *p = heap; p < top; p += OBJ_BYTES(((Obj *)p)->n)) {
        Obj *o = (Obj *)p;
        if (o->meta & MARKED) { o->aux = (Obj *)to; to += OBJ_BYTES(o->n); }
        else { gcs.freed++; gcs.freed_bytes += OBJ_BYTES(o->n); }
    }
    for (int i = 0; i < rt_nroots; i++) *rt_roots[i] = fwd(*rt_roots[i]);   /* 2. update pointers */
    for (char *p = heap; p < top; p += OBJ_BYTES(((Obj *)p)->n)) {
        Obj *o = (Obj *)p;
        if (o->meta & MARKED) for (uint32_t i = 0; i < o->n; i++) o->f[i] = fwd(o->f[i]);
    }
    for (char *p = heap; p < top; ) {             /* 3. slide */
        Obj *o = (Obj *)p; size_t sz = OBJ_BYTES(o->n);
        if (o->meta & MARKED) {
            Obj *dest = o->aux;
            if (dest != o) { memmove(dest, o, sz); moved++; }
            dest->meta &= ~MARKED; dest->aux = NULL;
        }
        p += sz;                                   /* sz was read before the move could overwrite o */
    }
#ifdef POISON
    memset(to, 0xAB, top - to);                    /* Lab 12: the space freed by compaction */
#endif
    top = to;
    gcs.live_bytes = top - heap; if (gcs.live_bytes > gcs.peak_bytes) gcs.peak_bytes = gcs.live_bytes;
    rt_pause(t0);
}

Obj *gc_new(uint32_t n) {
    size_t sz = OBJ_BYTES(n);
    if (top + sz > heap_end) gc_collect();
    if (top + sz > heap_end) {
        printf("out of memory: need %zu bytes; free %.2f MB, all in one piece\n", sz, (heap_end - top) / 1048576.0);
        gc_stats(stdout); exit(3);
    }
    Obj *o = (Obj *)top; top += sz;
    memset(o, 0, sz); o->n = n;
    gcs.allocs++; gcs.alloc_bytes += sz; rt_hold(sz);
    return o;
}
void gc_set(Obj *o, uint32_t i, Val v) { o->f[i] = v; }
void gc_root_set(Val *r, Val v) { *r = v; }
void gc_stats(FILE *out) {
    char extra[64]; snprintf(extra, sizeof extra, "objects moved %llu", (unsigned long long)moved);
    rt_print_stats(out, extra);
}
