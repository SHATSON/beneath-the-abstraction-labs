/* rt.h - the tiny runtime that every collector in this chapter manages.
   A value (Val) is a machine word: an object pointer, NIL (0), or a small integer tagged with a 1 in the
   low bit.  An object has a header and n fields, each a Val.  The mutator (the program) reaches objects
   only through roots on a shadow stack and through fields of other objects, and it changes pointers only
   through two calls, so that every collector can see every pointer write:
       SETR(r, v)         store v in the rooted local variable r
       gc_set(o, i, v)    store v in field i of object o
   Collectors may move objects (Labs 4, 5, 11): after any allocation, an Obj * held in a C variable that is
   not a root may be stale.  Read objects through roots: P(r) is the object in root r. */
#ifndef RT_H
#define RT_H
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>

typedef uintptr_t Val;
typedef struct Obj Obj;
struct Obj {
    uint32_t n;            /* number of fields */
    uint32_t meta;         /* collector's use: mark bits, reference count, colour, age */
    Obj *aux;              /* collector's use: forwarding pointer, list link */
    Val f[];               /* the fields */
};

#define NIL        ((Val)0)
#define INT(i)     ((Val)(((uintptr_t)(intptr_t)(i) << 1) | 1))
#define IS_INT(v)  ((v) & 1)
#define TO_INT(v)  ((intptr_t)(v) >> 1)
#define IS_PTR(v)  ((v) != NIL && !IS_INT(v))
#define PTR(v)     ((Obj *)(v))
#define VAL(o)     ((Val)(o))
#define OBJ_BYTES(n) (sizeof(Obj) + (size_t)(n) * sizeof(Val))

/* the shadow stack: addresses of the mutator's root variables */
#define MAX_ROOTS 4096
extern Val *rt_roots[MAX_ROOTS];
extern int rt_nroots;
#define ROOT(r)       Val r = NIL; rt_roots[rt_nroots++] = &r
#define UNROOT(k)     rt_unroot(k)
#define SETR(r, v)    gc_root_set(&(r), (v))
#define P(r)          PTR(r)

/* what each collector provides */
void gc_init(size_t heap_bytes);         /* heap_bytes: the collector's budget (ignored by some) */
Obj *gc_new(uint32_t n);                 /* a new object with n NIL fields; may collect first */
void gc_set(Obj *o, uint32_t i, Val v);  /* o->f[i] = v, plus whatever barrier the collector needs */
void gc_root_set(Val *r, Val v);         /* *r = v, plus barrier (reference counting needs one) */
void gc_collect(void);                   /* a full collection now */
void gc_stats(FILE *out);                /* one line of statistics */
const char *gc_name(void);

/* shared statistics, kept by rt.c */
typedef struct {
    uint64_t allocs, alloc_bytes, collections, freed, freed_bytes;
    uint64_t live_bytes, peak_bytes;     /* bytes in objects the collector still holds */
    double pause_total, pause_max;       /* milliseconds */
} GcStats;
extern GcStats gcs;
double rt_now_ms(void);
void rt_pause(double start_ms);          /* record one pause that began at start_ms */
void rt_hold(int64_t bytes);             /* live_bytes += bytes, and track the peak */
extern int rt_frozen;                    /* set before the final collection: its pause is not counted */
void rt_unroot(int k);                   /* pop k roots, setting each to NIL first (so RC sees it) */
void rt_print_stats(FILE *out, const char *extra);
#endif
