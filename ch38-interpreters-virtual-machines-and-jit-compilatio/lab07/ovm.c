/* ovm.c - Lab 7: Mini with objects, and four ways to find a property, chosen when it is compiled:
       -DOBJ=1  dictionary:  each object has its own hash table, keyed by the property's name string
       -DOBJ=2  shapes:      objects with the same properties added in the same order share a Shape
                             (a "hidden class") that maps names to slot numbers; each access searches it
       -DOBJ=3  shapes + a monomorphic inline cache: each GETPROP/SETPROP remembers the last shape it
                             saw and the slot it found, and skips the search when the shape matches
       -DOBJ=4  shapes + a polymorphic inline cache with 4 entries per instruction
       ovm [--stats] prog.mini
   Values are tagged 64-bit words: an integer n is stored as n << 1, an object as its address | 1.
   Objects are never freed (garbage collection is Chapter 39). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "front.h"
#include "bc.h"

#ifndef OBJ
#define OBJ 3
#endif

typedef int64_t Value;
#define IS_INT(v) (((v) & 1) == 0)
#define INT(v) ((v) >> 1)
#define MKINT(n) ((Value)((uint64_t)(n) << 1))
#define OBJP(v) ((Obj *)((v) & ~(Value)1))
#define MKOBJ(p) ((Value)(p) | 1)

static BcProgram *BP;
static long long lookups, hits, misses;               /* --stats */

/* ---------- objects ---------- */
#if OBJ == 1
typedef struct Entry { const char *key; Value value; } Entry;
typedef struct Obj { int count, cap; Entry *table; } Obj;   /* open addressing, cap a power of two */

static uint32_t hash(const char *s) { uint32_t h = 2166136261u; while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }
static Entry *find_entry(Obj *o, const char *key) {
    uint32_t i = hash(key) & (o->cap - 1);
    while (o->table[i].key && strcmp(o->table[i].key, key)) i = (i + 1) & (o->cap - 1);
    return &o->table[i];
}
static Obj *new_object(void) { Obj *o = calloc(1, sizeof *o); o->cap = 8; o->table = calloc(8, sizeof(Entry)); return o; }
static int get_prop(Obj *o, int name, Value *out, void *ic) {
    (void)ic; lookups++;
    Entry *e = find_entry(o, BP->names[name]);
    if (!e->key) return 0;
    *out = e->value; return 1;
}
static void set_prop(Obj *o, int name, Value v, void *ic) {
    (void)ic; lookups++;
    if ((o->count + 1) * 2 > o->cap) {                 /* keep the table at most half full */
        Entry *old = o->table; int oldcap = o->cap;
        o->cap *= 2; o->table = calloc(o->cap, sizeof(Entry)); o->count = 0;
        for (int i = 0; i < oldcap; i++) if (old[i].key) { *find_entry(o, old[i].key) = old[i]; o->count++; }
        free(old);
    }
    Entry *e = find_entry(o, BP->names[name]);
    if (!e->key) { e->key = BP->names[name]; o->count++; }
    e->value = v;
}
#else
typedef struct Shape {
    int nprops; int *names;                            /* names[i] is stored in slot i */
    struct Shape **next; int *next_name; int nnext;    /* transitions: add a property -> another shape */
} Shape;
typedef struct Obj { Shape *shape; Value *slots; } Obj;

static Shape root_shape;
static Shape *transition(Shape *s, int name) {         /* the shape after adding property 'name' to s */
    for (int i = 0; i < s->nnext; i++) if (s->next_name[i] == name) return s->next[i];
    Shape *t = calloc(1, sizeof *t);
    t->nprops = s->nprops + 1; t->names = malloc(t->nprops * sizeof(int));
    memcpy(t->names, s->names, s->nprops * sizeof(int)); t->names[s->nprops] = name;
    s->next = realloc(s->next, (s->nnext + 1) * sizeof *s->next); s->next_name = realloc(s->next_name, (s->nnext + 1) * sizeof(int));
    s->next[s->nnext] = t; s->next_name[s->nnext++] = name;
    return t;
}
static int slot_of(Shape *s, int name) {               /* the uncached lookup: search the shape */
    lookups++;
    for (int i = 0; i < s->nprops; i++) if (s->names[i] == name) return i;
    return -1;
}
static Obj *new_object(void) { Obj *o = calloc(1, sizeof *o); o->shape = &root_shape; return o; }

#if OBJ == 2
typedef void IC;
#elif OBJ == 3
typedef struct IC { Shape *shape; int slot; Shape *to; } IC;   /* to: for a SETPROP that adds the property */
#define NWAYS 1
#else
typedef struct IC { Shape *shape[4]; int slot[4]; Shape *to[4]; int n; } IC;
#define NWAYS 4
#endif

static void add_prop(Obj *o, int name, Value v) {
    Shape *t = transition(o->shape, name);
    o->slots = realloc(o->slots, t->nprops * sizeof(Value));
    o->slots[t->nprops - 1] = v; o->shape = t;
}

#if OBJ == 2
static int get_prop(Obj *o, int name, Value *out, IC *ic) {
    (void)ic; int i = slot_of(o->shape, name); if (i < 0) return 0;
    *out = o->slots[i]; return 1;
}
static void set_prop(Obj *o, int name, Value v, IC *ic) {
    (void)ic; int i = slot_of(o->shape, name);
    if (i >= 0) o->slots[i] = v; else add_prop(o, name, v);
}
#else
#if OBJ == 3
#define IC_FIND(ic, s, k) ((ic)->shape == (s) ? ((k) = 0, 1) : 0)
#define IC_SHAPE(ic, k) ((ic)->shape)
#define IC_SLOT(ic, k) ((void)(k), (ic)->slot)
#define IC_TO(ic, k) ((void)(k), (ic)->to)
static void ic_fill(IC *ic, Shape *s, int slot, Shape *to) { ic->shape = s; ic->slot = slot; ic->to = to; }
#else
static inline int ic_find4(IC *ic, Shape *s, int *k) { for (int j = 0; j < ic->n; j++) if (ic->shape[j] == s) { *k = j; return 1; } return 0; }
#define IC_FIND(ic, s, k) ic_find4(ic, s, &(k))
#define IC_SHAPE(ic, k) ((ic)->shape[k])
#define IC_SLOT(ic, k) ((ic)->slot[k])
#define IC_TO(ic, k) ((ic)->to[k])
static void ic_fill(IC *ic, Shape *s, int slot, Shape *to) {
    if (ic->n == NWAYS) return;                        /* megamorphic: stop caching new shapes */
    ic->shape[ic->n] = s; ic->slot[ic->n] = slot; ic->to[ic->n] = to; ic->n++;
}
#endif
static int get_prop(Obj *o, int name, Value *out, IC *ic) {
    int k;
    if (IC_FIND(ic, o->shape, k)) { hits++; *out = o->slots[IC_SLOT(ic, k)]; return 1; }
    misses++;
    int i = slot_of(o->shape, name); if (i < 0) return 0;
    ic_fill(ic, o->shape, i, NULL);
    *out = o->slots[i]; return 1;
}
static void set_prop(Obj *o, int name, Value v, IC *ic) {
    int k;
    if (IC_FIND(ic, o->shape, k)) {
        hits++;
        if (!IC_TO(ic, k)) { o->slots[IC_SLOT(ic, k)] = v; return; }
        Shape *t = IC_TO(ic, k);                       /* a cached transition: adding the property */
        o->slots = realloc(o->slots, t->nprops * sizeof(Value));
        o->slots[t->nprops - 1] = v; o->shape = t; return;
    }
    misses++;
    Shape *before = o->shape;
    int i = slot_of(before, name);
    if (i >= 0) { o->slots[i] = v; ic_fill(ic, before, i, NULL); }
    else { add_prop(o, name, v); ic_fill(ic, before, o->shape->nprops - 1, o->shape); }
}
#endif
#endif

/* ---------- the VM: Lab 3's stack VM, with tagged values ---------- */
#define STACK_SIZE (1 << 20)
typedef struct { BcFunc *fn; const uint8_t *pc; Value *base; } Frame;

static void error(BcFunc *fn, const uint8_t *pc, const char *msg) {
    fflush(stdout); fprintf(stderr, "line %d: runtime error: %s\n", fn->lines[pc - fn->code], msg); exit(1);
}

static void run(BcProgram *bp) {
    Value *stack = calloc(STACK_SIZE, sizeof *stack), *globals = calloc(bp->nglobals + 1, sizeof *globals);
    for (int i = 0; i <= bp->nglobals; i++) globals[i] = MKINT(0);
#if OBJ >= 3
    IC **ics = calloc(bp->nfuncs, sizeof *ics);        /* one cache per byte offset: simple, if wasteful */
    for (int f = 0; f < bp->nfuncs; f++) ics[f] = calloc(bp->funcs[f].len, sizeof(IC));
    IC *ic = ics[0];
#define CACHE (&ic[pc - fn->code])
#else
#define CACHE NULL
#endif
    Frame *frames = malloc(10000 * sizeof *frames); int nframes = 0;
    BcFunc *fn = &bp->funcs[0];
    const uint8_t *pc = fn->code;
    Value *base = stack, *sp = stack;
#define ARG bc_arg(pc + 1)
#define INTS(a, b) if (!IS_INT(a) || !IS_INT(b)) error(fn, pc, "operands must be integers")
#define ARITH(expr) { Value b = sp[-1], a = sp[-2]; INTS(a, b); sp--; sp[-1] = (expr); pc++; break; }
    for (;;) {
        switch (*pc) {
        case BC_CONST:  *sp++ = MKINT(ARG); pc += 5; break;
        case BC_LOADL:  *sp++ = base[ARG]; pc += 5; break;
        case BC_STOREL: base[ARG] = *--sp; pc += 5; break;
        case BC_LOADG:  *sp++ = globals[ARG]; pc += 5; break;
        case BC_STOREG: globals[ARG] = *--sp; pc += 5; break;
        case BC_ADD: ARITH(a + b)                          /* (x<<1) + (y<<1) == (x+y)<<1 */
        case BC_SUB: ARITH(a - b)
        case BC_MUL: ARITH(MKINT(INT(a) * INT(b)))
        case BC_DIV: if (sp[-1] == MKINT(0)) error(fn, pc, "division by zero"); ARITH(MKINT(INT(a) / INT(b)))
        case BC_MOD: if (sp[-1] == MKINT(0)) error(fn, pc, "division by zero"); ARITH(MKINT(INT(a) % INT(b)))
        case BC_LT: ARITH(MKINT(a < b))                    /* shifting preserves the order */
        case BC_LE: ARITH(MKINT(a <= b))
        case BC_GT: ARITH(MKINT(a > b))
        case BC_GE: ARITH(MKINT(a >= b))
        case BC_EQ: sp--; sp[-1] = MKINT(sp[-1] == sp[0]); pc++; break;   /* objects compare by identity */
        case BC_NE: sp--; sp[-1] = MKINT(sp[-1] != sp[0]); pc++; break;
        case BC_NEG: if (!IS_INT(sp[-1])) error(fn, pc, "operand must be an integer"); sp[-1] = -sp[-1]; pc++; break;
        case BC_NOT: sp[-1] = MKINT(sp[-1] == MKINT(0)); pc++; break;
        case BC_JUMP: pc = fn->code + ARG; break;
        case BC_JUMPF: if (*--sp == MKINT(0)) pc = fn->code + ARG; else pc += 5; break;
        case BC_CALL: {
            BcFunc *callee = &bp->funcs[ARG];
            if (nframes == 10000 || sp + 256 > stack + STACK_SIZE) error(fn, pc, "stack overflow");
            frames[nframes++] = (Frame){fn, pc + 5, base};
            base = sp - callee->nparams;
            for (int i = callee->nparams; i < callee->nlocals; i++) *sp++ = MKINT(0);
#if OBJ >= 3
            ic = ics[ARG];
#endif
            fn = callee; pc = fn->code;
            break;
        }
        case BC_RET: {
            Value r = sp[-1];
            sp = base; *sp++ = r;
            Frame *f = &frames[--nframes];
            fn = f->fn; pc = f->pc; base = f->base;
#if OBJ >= 3
            ic = ics[fn - bp->funcs];
#endif
            break;
        }
        case BC_PRINT: {
            Value v = *--sp;
            if (IS_INT(v)) printf("%lld\n", (long long)INT(v)); else printf("<object>\n");
            pc++; break;
        }
        case BC_POP: sp--; pc++; break;
        case BC_DUP: sp[0] = sp[-1]; sp++; pc++; break;
        case BC_HALT: return;
        case BC_NEWOBJ: *sp++ = MKOBJ(new_object()); pc++; break;
        case BC_GETPROP: {
            Value o = sp[-1];
            if (IS_INT(o)) error(fn, pc, "only objects have properties");
            if (!get_prop(OBJP(o), ARG, &sp[-1], CACHE)) {
                char msg[100]; snprintf(msg, sizeof msg, "no property '%s'", bp->names[ARG]); error(fn, pc, msg);
            }
            pc += 5; break;
        }
        case BC_SETPROP: {
            Value v = sp[-1], o = sp[-2]; sp -= 2;
            if (IS_INT(o)) error(fn, pc, "only objects have properties");
            set_prop(OBJP(o), ARG, v, CACHE);
            pc += 5; break;
        }
        default: error(fn, pc, "bad opcode");
        }
    }
}

int main(int argc, char **argv) {
    const char *path = NULL; int stats = 0;
    for (int i = 1; i < argc; i++) { if (!strcmp(argv[i], "--stats")) stats = 1; else path = argv[i]; }
    if (!path) { fprintf(stderr, "usage: ovm [--stats] prog.mini\n"); return 2; }
    BP = compile_stack(parse_program(read_file(path), path));
    run(BP);
    if (stats) fprintf(stderr, "uncached lookups %lld, cache hits %lld, cache misses %lld\n", lookups, hits, misses);
    return 0;
}
