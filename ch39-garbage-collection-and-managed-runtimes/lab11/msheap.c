/* msheap.c - Lab 11: mark-sweep over one contiguous heap of fixed size, with a free list.
   Unlike Lab 3, this collector manages its own memory, so fragmentation becomes visible.  The heap is a
   sequence of chunks: objects and free chunks.  Chunk sizes are rounded up to 16 bytes.  A free chunk has the
   FREE bit in meta, its size in bytes in n and the next free chunk in aux, so it needs only a header.
   Allocation is next-fit: search the free list from where the last search stopped, and split the chunk
   found.  Sweeping walks the whole heap in address order, frees unmarked
   objects, merges neighbouring free chunks, and rebuilds the free list.  When no chunk is big enough even
   after a collection, the program fails, and the collector reports how fragmented the free space was. */
#include <stdlib.h>
#include <string.h>
#include "rt.h"

#define MARKED 1u
#define FREE   2u
#define CHUNK(n) ((OBJ_BYTES(n) + 15) & ~(size_t)15)   /* bytes an object of n fields occupies */
static char *heap, *heap_end;
static Obj *free_list, **rover_link = &free_list;   /* next-fit resumes at *rover_link */
static Obj **stack; static size_t sp, cap;
static double frag_sum; static uint64_t frag_n;

const char *gc_name(void) { return "ms-freelist"; }
static size_t chunk_size(Obj *c) { return (c->meta & FREE) ? (size_t)c->n : CHUNK(c->n); }
static void make_free(Obj *c, size_t sz) { c->n = (uint32_t)sz; c->meta = FREE; }

void gc_init(size_t bytes) {
    heap = malloc(bytes); heap_end = heap + bytes;
    if (!heap) { perror("malloc"); exit(1); }
    free_list = (Obj *)heap; make_free(free_list, bytes); free_list->aux = NULL;
}

static void push(Val v) {
    if (!IS_PTR(v) || (PTR(v)->meta & MARKED)) return;
    PTR(v)->meta |= MARKED;
    if (sp == cap) stack = realloc(stack, (cap = cap ? 2 * cap : 4096) * sizeof *stack);
    stack[sp++] = PTR(v);
}

/* free space: total, largest chunk, number of chunks */
static void free_space(size_t *total, size_t *largest, size_t *count) {
    *total = *largest = *count = 0;
    for (Obj *c = free_list; c; c = c->aux) { size_t s = c->n; *total += s; if (s > *largest) *largest = s; (*count)++; }
}

void gc_collect(void) {
    double t0 = rt_now_ms();
    for (int i = 0; i < rt_nroots; i++) push(*rt_roots[i]);
    while (sp) { Obj *o = stack[--sp]; for (uint32_t i = 0; i < o->n; i++) push(o->f[i]); }
    Obj **tail = &free_list; Obj *run = NULL;     /* run: the free chunk being grown by merging */
    size_t live = 0;
    for (char *p = heap; p < heap_end; ) {
        Obj *c = (Obj *)p; size_t sz = chunk_size(c);
        if (c->meta & MARKED) { c->meta &= ~MARKED; live += sz; run = NULL; }
        else {
            if (!(c->meta & FREE)) { gcs.freed++; gcs.freed_bytes += sz; }
            if (run) run->n += sz;                 /* merge with the free chunk just before it */
            else { make_free(c, sz); *tail = c; tail = &c->aux; run = c; }
#ifdef POISON
            if (sz > sizeof(Obj)) memset((char *)c + sizeof(Obj), 0xAB, sz - sizeof(Obj));
#endif
        }
        p += sz;
    }
    *tail = NULL; rover_link = &free_list;
    gcs.live_bytes = live; if (live > gcs.peak_bytes) gcs.peak_bytes = live;
    size_t total, largest, count; free_space(&total, &largest, &count);
    if (total) { frag_sum += 1.0 - (double)largest / total; frag_n++; }
    rt_pause(t0);
}

static Obj *fit(size_t need) {                     /* next-fit search; splits the chunk it finds */
    Obj **link = rover_link, *start = *link;
    int wrapped = 0;
    for (;;) {
        Obj *c = *link;
        if (!c) {                                  /* end of the list: wrap around once */
            if (wrapped++) return NULL;
            link = &free_list; c = *link;
            if (!c) return NULL;
        }
        if (wrapped && c == start) return NULL;    /* came all the way round */
        size_t sz = c->n;
        if (sz >= need) {
            if (sz > need) {                       /* split: the rest (at least 16 bytes) stays free, in c's place */
                Obj *rest = (Obj *)((char *)c + need); make_free(rest, sz - need); rest->aux = c->aux; *link = rest;
            } else *link = c->aux;
            rover_link = link;
            c->meta = 0;
            return c;
        }
        link = &c->aux;
    }
}

Obj *gc_new(uint32_t n) {
    size_t need = CHUNK(n);
    Obj *o = fit(need);
    if (!o) { gc_collect(); o = fit(need); }
    if (!o) {
        size_t total, largest, count; free_space(&total, &largest, &count);
        fprintf(stdout, "out of memory: need %zu bytes in one piece; free %.2f MB in %zu chunks, the largest %zu bytes\n",
                need, total / 1048576.0, count, largest);
        gc_stats(stdout); exit(3);
    }
    o->n = n; memset(o->f, 0, (size_t)n * sizeof(Val)); o->aux = NULL;
    gcs.allocs++; gcs.alloc_bytes += OBJ_BYTES(n); rt_hold(OBJ_BYTES(n));
    return o;
}
void gc_set(Obj *o, uint32_t i, Val v) { o->f[i] = v; }
void gc_root_set(Val *r, Val v) { *r = v; }
void gc_stats(FILE *out) {
    char extra[96]; snprintf(extra, sizeof extra, "average fragmentation after a collection %.1f%%",
                             frag_n ? 100 * frag_sum / frag_n : 0.0);
    rt_print_stats(out, extra);
}
