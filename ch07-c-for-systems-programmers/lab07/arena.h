/* arena.h - a bump allocator: allocate by moving a pointer, free everything at once. */
#ifndef ARENA_H
#define ARENA_H
#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

typedef struct {
    unsigned char *base;
    size_t cap, used;
} arena_t;

static inline int arena_init(arena_t *a, size_t cap)
{
    a->base = malloc(cap);
    a->cap = cap;
    a->used = 0;
    return a->base ? 0 : -1;
}

/* Returns memory aligned to 'align' (a power of two), or NULL if the arena is full. */
static inline void *arena_alloc(arena_t *a, size_t size, size_t align)
{
    uintptr_t p = (uintptr_t)(a->base + a->used);
    uintptr_t aligned = (p + align - 1) & ~(uintptr_t)(align - 1);
    size_t offset = (size_t)(aligned - (uintptr_t)a->base);
    if (offset > a->cap || size > a->cap - offset) return NULL;   /* no overflow possible */
    a->used = offset + size;
    return (void *)aligned;
}

#define ARENA_NEW(a, T) ((T *)arena_alloc((a), sizeof(T), alignof(T)))

static inline void arena_reset(arena_t *a) { a->used = 0; }   /* "free" everything */
static inline void arena_destroy(arena_t *a) { free(a->base); a->base = NULL; }
#endif
