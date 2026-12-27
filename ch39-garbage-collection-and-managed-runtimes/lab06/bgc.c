/* bgc.c - Lab 6: the Boehm-Demers-Weiser conservative collector as a drop-in malloc for C.
   1. binary trees with GC_MALLOC and no free(), against malloc/free: does the heap stay bounded?
   2. a disguised pointer: an integer that happens to hold an object's address keeps it alive, because a
      conservative collector cannot tell an integer from a pointer.
   3. GC_MALLOC_ATOMIC: memory the collector need not scan, for data with no pointers in it. */
#include <gc.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>

typedef struct Node { struct Node *l, *r; } Node;
static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }

static Node *make_gc(int d) {
    Node *n = GC_MALLOC(sizeof *n);              /* zeroed; no free() anywhere */
    if (d > 0) { n->l = make_gc(d - 1); n->r = make_gc(d - 1); }
    return n;
}
static Node *make_malloc(int d) {
    Node *n = calloc(1, sizeof *n);
    if (d > 0) { n->l = make_malloc(d - 1); n->r = make_malloc(d - 1); }
    return n;
}
static void free_tree(Node *n) { if (n) { free_tree(n->l); free_tree(n->r); free(n); } }
static long count(Node *n) { return n ? 1 + count(n->l) + count(n->r) : 0; }

static volatile uintptr_t disguised;             /* volatile and global: the compiler must keep it in memory */
static volatile int finalized;
static void on_finalize(void *obj, void *data) { (void)obj; (void)data; finalized = 1; }
static __attribute__((noinline)) void make_big(void) {   /* the only real pointer dies with this frame */
    char *big = GC_MALLOC(16 << 20);
    GC_REGISTER_FINALIZER(big, on_finalize, NULL, NULL, NULL);
    disguised = (uintptr_t)big;
}
static __attribute__((noinline)) void flip(void) { disguised = ~disguised; }   /* same information, not an address */
static __attribute__((noinline)) void scrub_stack(void) { volatile char junk[4096]; for (int i = 0; i < 4096; i++) junk[i] = 0; (void)junk; }
static unsigned char *keep[50];
static uint64_t rng = 88172645463325252ull;
static uint64_t next_rand(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

int main(void) {
    GC_INIT();
    printf("### 1. 2,000 trees of depth 12 (8,191 nodes each), never freed\n");
    long c = 0; double t = now_ms();
    for (int i = 0; i < 2000; i++) c += count(make_gc(12));
    printf("  GC_MALLOC: %ld nodes in %.0f ms; collections %lu; heap %.1f MB\n", c, now_ms() - t,
           (unsigned long)GC_get_gc_no(), GC_get_heap_size() / 1048576.0);
    c = 0; t = now_ms();
    for (int i = 0; i < 2000; i++) { Node *n = make_malloc(12); c += count(n); free_tree(n); }
    printf("  malloc/free: %ld nodes in %.0f ms\n", c, now_ms() - t);

    printf("### 2. a 16 MB object whose only reference is disguised as an integer\n");
    make_big(); scrub_stack();
    GC_gcollect(); GC_invoke_finalizers();
    printf("  integer holds the address:    collected? %s; heap %.1f MB\n", finalized ? "yes" : "no", GC_get_heap_size() / 1048576.0);
    flip(); scrub_stack();
    GC_gcollect(); GC_invoke_finalizers(); GC_gcollect();
    printf("  integer holds ~address:       collected? %s; free in heap %.1f MB\n", finalized ? "yes" : "no",
           GC_get_free_bytes() / 1048576.0);

    printf("### 3. 200 arrays of 1 MB of random bytes (pointer-free data), 50 kept at a time\n");
    for (int atomic = 0; atomic <= 1; atomic++) {
        size_t before = GC_get_gc_no(); t = now_ms(); uint64_t sum = 0;
        for (int i = 0; i < 200; i++) {
            uint64_t *a = atomic ? GC_MALLOC_ATOMIC(1 << 20) : GC_MALLOC(1 << 20);
            for (int k = 0; k < (1 << 17); k++) a[k] = next_rand();
            keep[i % 50] = (unsigned char *)a;
        }
        GC_gcollect();
        for (int i = 0; i < 50; i++) sum += keep[i][i];
        double ms = now_ms() - t;
        for (int i = 0; i < 50; i++) keep[i] = NULL;
        GC_gcollect();
        printf("  %-17s %.0f ms, collections %lu (checksum %llu); still in use after dropping all: %.1f MB\n",
               atomic ? "GC_MALLOC_ATOMIC:" : "GC_MALLOC:", ms, (unsigned long)(GC_get_gc_no() - before),
               (unsigned long long)(sum % 1000), (GC_get_heap_size() - GC_get_free_bytes()) / 1048576.0);
    }
    return 0;
}
