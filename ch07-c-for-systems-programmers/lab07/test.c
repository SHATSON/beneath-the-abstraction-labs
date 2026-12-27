/* test.c - test the arena and vector, then compare the arena with malloc/free. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "arena.h"
#include "bench.h"
#include "vec.h"

struct point { double x, y; };
struct node { struct node *next; int value; };

#define NODES 1000000
static arena_t A;

static void build_malloc(void *arg)
{
    (void)arg;
    struct node *head = NULL;
    for (int i = 0; i < NODES; i++) {
        struct node *n = malloc(sizeof *n);
        n->value = i; n->next = head; head = n;
    }
    while (head) { struct node *n = head->next; free(head); head = n; }
}

static void build_arena(void *arg)
{
    (void)arg;
    struct node *head = NULL;
    for (int i = 0; i < NODES; i++) {
        struct node *n = ARENA_NEW(&A, struct node);
        n->value = i; n->next = head; head = n;
    }
    arena_reset(&A);                                 /* free a million nodes at once */
}

int main(void)
{
    /* Arena: alignment, exhaustion, reset. */
    arena_t a;
    assert(arena_init(&a, 64) == 0);
    char *c = arena_alloc(&a, 1, 1);
    struct point *p = ARENA_NEW(&a, struct point);
    assert(c && p && (uintptr_t)p % alignof(struct point) == 0);
    assert((unsigned char *)p - a.base == 8);        /* 1 byte, 7 bytes padding, then p */
    assert(arena_alloc(&a, 48, 8) == NULL);          /* 24 used + 48 > 64: refused */
    assert(arena_alloc(&a, SIZE_MAX, 1) == NULL);    /* absurd sizes can't wrap around */
    arena_reset(&a);
    assert(arena_alloc(&a, 64, 1) != NULL);
    arena_destroy(&a);

    /* Vector of ints and of structs. */
    VEC(int) vi = {0};
    for (int i = 0; i < 1000; i++) assert(vec_push(&vi, i * i) == 0);
    assert(vi.len == 1000 && vi.cap == 1024 && vi.data[999] == 999 * 999);
    vec_free(&vi);
    VEC(struct point) vp = {0};
    assert(vec_push(&vp, ((struct point){ 1.5, -2.5 })) == 0);
    assert(vp.len == 1 && vp.data[0].y == -2.5);
    vec_free(&vp);
    puts("all tests passed");

    assert(arena_init(&A, NODES * sizeof(struct node)) == 0);
    double tpns = tsc_per_ns();
    printf("1M list nodes, allocate + free all: malloc %.1f ms, arena %.1f ms\n",
           measure(build_malloc, NULL, 5, NULL) / tpns / 1e6,
           measure(build_arena, NULL, 5, NULL) / tpns / 1e6);
    arena_destroy(&A);
    return 0;
}
