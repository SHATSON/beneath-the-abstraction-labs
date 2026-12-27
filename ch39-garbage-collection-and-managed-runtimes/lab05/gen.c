/* gen.c - Lab 5: a generational collector.
   New objects are bump-allocated in a small nursery.  A minor collection copies the nursery objects that
   are still reachable into the old generation (every survivor is promoted at once) and empties the nursery.
   The old generation is malloc'd objects collected by mark-sweep, as in Lab 3, but only when it has grown
   enough; a minor collection never looks at it, except through the remembered set.
   The remembered set: a minor collection traces from the roots only, so it would miss a young object whose
   only reference is a field of an old object.  The write barrier in gc_set records each old object that has
   a young pointer stored into it, and the minor collection treats those objects' fields as extra roots.
   Build with -DNO_BARRIER to leave the barrier out (Lab 12 uses that). */
#include <stdlib.h>
#include <string.h>
#include "rt.h"

#define MARKED 1u
#define REMEMBERED 2u
static char *nursery, *ntop, *nlimit;
static size_t nursery_size;
static Obj *old;                                   /* every old object, through aux */
static size_t old_bytes, old_next, old_budget;
static Obj **remset; static size_t nrem, caprem;
static uint64_t minors, majors, promoted, promoted_bytes, barrier_hits;
static double minor_max, major_max;

const char *gc_name(void) { return "generational"; }
static int young(Val v) { return IS_PTR(v) && (char *)PTR(v) >= nursery && (char *)PTR(v) < nlimit; }

void gc_init(size_t heap) {
    const char *e = getenv("NURSERY_MB");          /* default 1 MB; the budget is for the old generation */
    nursery_size = (size_t)(e ? atof(e) * 1048576 : 1 << 20);
    nursery = malloc(nursery_size); ntop = nursery; nlimit = nursery + nursery_size;
    old_budget = old_next = heap;
}

/* ---- minor collection ---- */
static Val promote(Val v) {
    if (!young(v)) return v;
    Obj *o = PTR(v);
    if (o->aux) return VAL(o->aux);                /* already promoted */
    size_t sz = OBJ_BYTES(o->n);
    Obj *c = malloc(sz);
    if (!c) { perror("malloc"); exit(1); }
    memcpy(c, o, sz); c->meta = 0;
    c->aux = old; old = c; old_bytes += sz;
    o->aux = c;
    promoted++; promoted_bytes += sz;
    return VAL(c);
}
static Obj **queue; static size_t nq, capq;
static void enqueue(Obj *o) {
    if (nq == capq) queue = realloc(queue, (capq = capq ? 2 * capq : 4096) * sizeof *queue);
    queue[nq++] = o;
}
static Val evacuate(Val v) {                       /* promote, and queue the new copy for scanning */
    if (!young(v)) return v;
    int fresh = PTR(v)->aux == NULL;
    Val c = promote(v);
    if (fresh) enqueue(PTR(c));
    return c;
}
static void minor(void) {
    double t0 = rt_now_ms();
    for (int i = 0; i < rt_nroots; i++) *rt_roots[i] = evacuate(*rt_roots[i]);
    for (size_t r = 0; r < nrem; r++) {            /* old objects with young pointers: their fields are roots */
        Obj *o = remset[r]; o->meta &= ~REMEMBERED;
        for (uint32_t i = 0; i < o->n; i++) o->f[i] = evacuate(o->f[i]);
    }
    nrem = 0;
    while (nq) {
        Obj *o = queue[--nq];
        for (uint32_t i = 0; i < o->n; i++) o->f[i] = evacuate(o->f[i]);
    }
    size_t used = ntop - nursery;
    ntop = nursery;
#ifdef POISON
    memset(nursery, 0xAB, used);                   /* Lab 12: a pointer left into the nursery now reads garbage */
#endif
    gcs.live_bytes = old_bytes;
    gcs.freed_bytes += used;
    minors++;
    if (rt_frozen) return;
    double d = rt_now_ms() - t0; if (d > minor_max) minor_max = d;
    rt_pause(t0);
}

/* ---- major collection: mark-sweep of the old generation (the nursery is empty when it runs) ---- */
static Obj **mstack; static size_t msp, mcap;
static void mpush(Val v) {
    if (!IS_PTR(v) || (PTR(v)->meta & MARKED)) return;
    PTR(v)->meta |= MARKED;
    if (msp == mcap) mstack = realloc(mstack, (mcap = mcap ? 2 * mcap : 4096) * sizeof *mstack);
    mstack[msp++] = PTR(v);
}
static void major(void) {
    double t0 = rt_now_ms();
    for (int i = 0; i < rt_nroots; i++) mpush(*rt_roots[i]);
    while (msp) { Obj *o = mstack[--msp]; for (uint32_t i = 0; i < o->n; i++) mpush(o->f[i]); }
    Obj **link = &old;
    while (*link) {
        Obj *o = *link;
        if (o->meta & MARKED) { o->meta &= ~MARKED; link = &o->aux; }
        else { *link = o->aux; old_bytes -= OBJ_BYTES(o->n); gcs.freed++; gcs.freed_bytes += OBJ_BYTES(o->n); free(o); }
    }
    gcs.live_bytes = old_bytes;
    old_next = 2 * old_bytes > old_budget ? 2 * old_bytes : old_budget;
    majors++;
    if (rt_frozen) return;
    double d = rt_now_ms() - t0; if (d > major_max) major_max = d;
    rt_pause(t0);
}

void gc_collect(void) { minor(); major(); }

Obj *gc_new(uint32_t n) {
    size_t sz = OBJ_BYTES(n);
    if (sz > nursery_size / 4) {                   /* a large object goes straight to the old generation */
        if (old_bytes + sz > old_next) { minor(); major(); }
        Obj *o = calloc(1, sz); o->n = n; o->aux = old; old = o; old_bytes += sz;
        gcs.allocs++; gcs.alloc_bytes += sz; rt_hold(sz);
        return o;
    }
    if (ntop + sz > nlimit) {
        minor();
        if (old_bytes > old_next) major();
    }
    Obj *o = (Obj *)ntop; ntop += sz;
    memset(o, 0, sz); o->n = n;
    gcs.allocs++; gcs.alloc_bytes += sz; rt_hold(sz);
    return o;
}

void gc_set(Obj *o, uint32_t i, Val v) {
    o->f[i] = v;
#ifndef NO_BARRIER
    if (young(v) && !young(VAL(o)) && !(o->meta & REMEMBERED)) {   /* the write barrier */
        o->meta |= REMEMBERED; barrier_hits++;
        if (nrem == caprem) remset = realloc(remset, (caprem = caprem ? 2 * caprem : 1024) * sizeof *remset);
        remset[nrem++] = o;
    }
#endif
}
void gc_root_set(Val *r, Val v) { *r = v; }
void gc_stats(FILE *out) {
    char extra[200];
    snprintf(extra, sizeof extra, "minor %llu (max %.2f ms), major %llu (max %.2f ms), promoted %llu objects (%.1f MB), "
             "remembered-set entries %llu", (unsigned long long)minors, minor_max, (unsigned long long)majors, major_max,
             (unsigned long long)promoted, promoted_bytes / 1048576.0, (unsigned long long)barrier_hits);
    rt_print_stats(out, extra);
}
