/* heap.c - kmalloc/kfree: a first-fit allocator over a virtual region that grows on demand */
#include "kernel.h"
#include "spinlock.h"
#include "vmm.h"

#define HEAP_START 0xffffc00000000000ULL
#define HEAP_MAX   (64ULL << 20)            /* 64 MiB of address space */
#define MAGIC_USED 0x5553454455534544ULL     /* "DESUDESU": fun to spot in a hex dump */
#define MAGIC_FREE 0x4545524645455246ULL     /* "FREEFREE" */

/* Every block starts with a header; blocks are contiguous and in address order,
 * so the next block is at (header + size) and prev is kept explicitly. */
struct block {
    uint64_t magic;
    uint64_t size;                          /* including this header */
    struct block *prev;                     /* previous block in memory, or NULL */
    uint64_t pad;                           /* keep payloads 32-byte aligned */
};
#define HDR sizeof(struct block)
#define MIN_SPLIT (HDR + 32)

static struct block *first;
static uint64_t heap_end = HEAP_START;      /* first unmapped byte */
static spinlock_t heap_lock;
static uint64_t n_alloc, n_free;

static struct block *next_of(struct block *b)
{
    struct block *n = (struct block *)((uint8_t *)b + b->size);
    return (uint64_t)n < heap_end ? n : NULL;
}

/* Map more pages at the end of the heap and add them as a free block. */
static bool grow(uint64_t bytes)
{
    bytes = ALIGN_UP(bytes, PAGE_SIZE);
    if (heap_end + bytes > HEAP_START + HEAP_MAX) return false;
    for (uint64_t off = 0; off < bytes; off += PAGE_SIZE) {
        uint64_t f = pmm_alloc();
        if (!f) return false;
        vmm_map(kernel_pml4, heap_end + off, f, PTE_W | PTE_NX);
    }
    struct block *b = (struct block *)heap_end;
    struct block *last = NULL;
    for (struct block *p = first; p; p = next_of(p)) last = p;
    heap_end += bytes;
    if (last && last->magic == MAGIC_FREE) { last->size += bytes; return true; }   /* extend it */
    *b = (struct block){ MAGIC_FREE, bytes, last, 0 };
    if (!first) first = b;
    return true;
}

void *kmalloc(size_t n)
{
    if (!n) return NULL;
    uint64_t need = ALIGN_UP(n, 32) + HDR;
    spin_lock(&heap_lock);
    for (;;) {
        for (struct block *b = first; b; b = next_of(b)) {
            if (b->magic != MAGIC_FREE || b->size < need) continue;
            if (b->size - need >= MIN_SPLIT) {           /* split: the rest stays free */
                struct block *rest = (struct block *)((uint8_t *)b + need);
                *rest = (struct block){ MAGIC_FREE, b->size - need, b, 0 };
                struct block *after = next_of(rest);
                if (after) after->prev = rest;
                b->size = need;
            }
            b->magic = MAGIC_USED;
            n_alloc++;
            spin_unlock(&heap_lock);
            return b + 1;
        }
        if (!grow(need)) { spin_unlock(&heap_lock); return NULL; }
    }
}

void kfree(void *p)
{
    if (!p) return;
    struct block *b = (struct block *)p - 1;
    spin_lock(&heap_lock);
    if (b->magic != MAGIC_USED) {
        uint64_t m = b->magic;
        spin_unlock(&heap_lock);
        panic("kfree(%p): %s (header magic %lx)", p, m == MAGIC_FREE ? "double free" : "not a heap block or corrupted", m);
    }
    b->magic = MAGIC_FREE;
    n_free++;
    struct block *n = next_of(b);
    if (n && n->magic == MAGIC_FREE) {                    /* merge with the next block */
        b->size += n->size;
        struct block *after = next_of(b);
        if (after) after->prev = b;
    }
    if (b->prev && b->prev->magic == MAGIC_FREE) {        /* merge into the previous block */
        b->prev->size += b->size;
        struct block *after = next_of(b->prev);
        if (after) after->prev = b->prev;
    }
    spin_unlock(&heap_lock);
}

void heap_stats(void)
{
    uint64_t used = 0, freeb = 0, nblocks = 0, nfree = 0, largest = 0;
    spin_lock(&heap_lock);
    for (struct block *b = first; b; b = next_of(b)) {
        nblocks++;
        if (b->magic == MAGIC_USED) used += b->size;
        else { freeb += b->size; nfree++; if (b->size > largest) largest = b->size; }
    }
    spin_unlock(&heap_lock);
    kprintf("heap: %lu KiB mapped, %lu blocks (%lu free), used %lu B, free %lu B, largest free %lu B, %lu allocs %lu frees\n",
            (uint64_t)((heap_end - HEAP_START) >> 10), nblocks, nfree, used, freeb, largest, n_alloc, n_free);
}
