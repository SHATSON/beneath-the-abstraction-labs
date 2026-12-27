/* inc.c - Lab 7: incremental mark-sweep with tri-colour marking.
   The work of Lab 3's collector is cut into small steps done during allocation, so the program never stops
   for a whole collection.  Colours: white = not reached yet, gray = reached but its fields not yet scanned
   (on the gray stack), black = reached and scanned (marked and off the stack).
   The invariant that makes this safe while the program keeps running: no black object points to a white
   one.  The program could break it by storing a pointer to a white object into a black object (or a root,
   since roots were scanned at the start) and then removing the other path to it.  So, during marking, the
   write barrier shades the new target of every store gray (Dijkstra's insertion barrier), and objects
   allocated during marking are born black.  When the gray stack is empty, marking is complete.  Sweeping
   is also done in steps, over the list as it stood when marking ended; objects allocated meanwhile go on a
   separate list.
   Build with -DNO_BARRIER to see what happens without the barrier (Lab 12). */
#include <stdlib.h>
#include "rt.h"

#define MARKED(o) ((o)->meta & 1)
enum { IDLE, MARK, SWEEP };
static int phase = IDLE;
static Obj *all;                                   /* objects allocated since the sweep began, through aux */
static Obj *sweeping, **cursor;                    /* the list being swept, and the position in it */
static size_t budget, next_gc;
static Obj **gray; static size_t ngray, capgray;
static uint64_t cycles, steps, forced;
#ifndef MARK_STEP
#define MARK_STEP 8                                /* objects scanned per allocation */
#endif
#define SWEEP_STEP 32                              /* objects swept per allocation */

const char *gc_name(void) { return "incremental"; }
void gc_init(size_t heap) { budget = next_gc = heap; }

static void shade(Val v) {                         /* white -> gray */
    if (!IS_PTR(v) || MARKED(PTR(v))) return;
    PTR(v)->meta |= 1;
    if (ngray == capgray) gray = realloc(gray, (capgray = capgray ? 2 * capgray : 4096) * sizeof *gray);
    gray[ngray++] = PTR(v);
}
static void start_cycle(void) {
    phase = MARK; cycles++;
    for (int i = 0; i < rt_nroots; i++) shade(*rt_roots[i]);
}
static int mark_step(int k) {                      /* returns 1 when marking is complete */
    while (k-- > 0 && ngray) { Obj *o = gray[--ngray]; for (uint32_t i = 0; i < o->n; i++) shade(o->f[i]); }
    return ngray == 0;
}
static int sweep_step(int k) {                     /* returns 1 when the sweep has reached the end */
    while (k-- > 0 && *cursor) {
        Obj *o = *cursor;
        if (MARKED(o)) { o->meta &= ~1u; cursor = &o->aux; }
        else {
            *cursor = o->aux;
            gcs.freed++; gcs.freed_bytes += OBJ_BYTES(o->n); rt_hold(-(int64_t)OBJ_BYTES(o->n));
            free(o);
        }
    }
    if (*cursor) return 0;
    *cursor = all; all = sweeping;                 /* done: the survivors go back in front of the new objects */
    return 1;
}
static void step(int mark_work, int sweep_work) {
    double t0 = rt_now_ms();
    if (phase == MARK && mark_step(mark_work)) { phase = SWEEP; sweeping = all; all = NULL; cursor = &sweeping; }
    else if (phase == SWEEP && sweep_step(sweep_work)) {
        phase = IDLE;
        next_gc = 2 * gcs.live_bytes > budget ? 2 * gcs.live_bytes : budget;
    }
    steps++;
    rt_pause(t0);
}

void gc_collect(void) {                            /* finish any cycle in progress, then a whole one */
    while (phase != IDLE) step(1 << 30, 1 << 30);
    start_cycle();
    while (phase != IDLE) step(1 << 30, 1 << 30);
}

Obj *gc_new(uint32_t n) {
    if (phase == IDLE && gcs.live_bytes + OBJ_BYTES(n) > next_gc) start_cycle();
    if (phase != IDLE) step(MARK_STEP, SWEEP_STEP);
    if (phase != IDLE && gcs.live_bytes > 2 * next_gc) {   /* falling behind: finish this cycle now */
        forced++;
        while (phase != IDLE) step(1 << 30, 1 << 30);
    }
    Obj *o = calloc(1, OBJ_BYTES(n));
    if (!o) { perror("calloc"); exit(1); }
    o->n = n; o->aux = all; all = o;
    if (phase == MARK) o->meta |= 1;               /* allocate black while marking */
    gcs.allocs++; gcs.alloc_bytes += OBJ_BYTES(n); rt_hold(OBJ_BYTES(n));
    return o;
}
void gc_set(Obj *o, uint32_t i, Val v) {
#ifndef NO_BARRIER
    if (phase == MARK) shade(v);                   /* the insertion barrier */
#endif
    o->f[i] = v;
}
void gc_root_set(Val *r, Val v) {
#ifndef NO_BARRIER
    if (phase == MARK) shade(v);
#endif
    *r = v;
}
void gc_stats(FILE *out) {
    char extra[128]; snprintf(extra, sizeof extra, "cycles %llu, in %llu steps; cycles finished at once %llu",
                              (unsigned long long)cycles, (unsigned long long)steps, (unsigned long long)forced);
    rt_print_stats(out, extra);
}
