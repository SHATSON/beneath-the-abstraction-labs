/* buddy.h: a binary buddy allocator over one power-of-two region.
 *
 * Blocks are 2^k bytes, MIN_ORDER <= k <= MAX_ORDER. A block of order k at
 * offset off has its buddy at off ^ 2^k. Freeing merges a block with its buddy
 * as long as the buddy is free and the same order. Per-block state lives in a
 * side table indexed by offset / 2^MIN_ORDER, so blocks carry no header.
 */
#include <stdint.h>
#include <stddef.h>
#include <sys/mman.h>

#define MIN_ORDER 5                         /* 32 bytes */
#define MAX_ORDER 30                        /* 1 GiB region */
#define NMIN (1UL << (MAX_ORDER - MIN_ORDER))

struct buddy {
	char *base;
	struct fb { struct fb *next, *prev; } *free[MAX_ORDER + 1];
	uint8_t *order;                         /* order of the block starting here, if any */
	uint8_t *isfree;                        /* 1 if that block is on a free list */
	size_t requested, allocated;            /* for measuring internal fragmentation */
};

static inline void b_push(struct buddy *b, int k, char *blk)
{
	struct fb *f = (struct fb *)blk;
	f->next = b->free[k]; f->prev = NULL;
	if (f->next) f->next->prev = f;
	b->free[k] = f;
	size_t i = (blk - b->base) >> MIN_ORDER; b->order[i] = k; b->isfree[i] = 1;
}
static inline void b_remove(struct buddy *b, int k, char *blk)
{
	struct fb *f = (struct fb *)blk;
	if (f->prev) f->prev->next = f->next; else b->free[k] = f->next;
	if (f->next) f->next->prev = f->prev;
	b->isfree[(blk - b->base) >> MIN_ORDER] = 0;
}

static inline int buddy_init(struct buddy *b)
{
	b->base = mmap(NULL, 1UL << MAX_ORDER, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
	b->order = mmap(NULL, NMIN, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	b->isfree = mmap(NULL, NMIN, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	for (int k = 0; k <= MAX_ORDER; k++) b->free[k] = NULL;
	b->requested = b->allocated = 0;
	b_push(b, MAX_ORDER, b->base);          /* one free block: everything */
	return 0;
}

static inline void *buddy_alloc(struct buddy *b, size_t n)
{
	int k = MIN_ORDER;
	while ((1UL << k) < n) k++;
	int j = k;
	while (j <= MAX_ORDER && !b->free[j]) j++;   /* smallest free block that fits */
	if (j > MAX_ORDER) return NULL;
	char *blk = (char *)b->free[j];
	b_remove(b, j, blk);
	while (j > k) {                         /* split, keeping the low half, freeing the high */
		j--;
		b_push(b, j, blk + (1UL << j));
	}
	size_t i = (blk - b->base) >> MIN_ORDER; b->order[i] = k; b->isfree[i] = 0;
	b->requested += n; b->allocated += 1UL << k;
	return blk;
}

static inline void buddy_free(struct buddy *b, void *p, size_t n)
{
	char *blk = p;
	int k = b->order[(blk - b->base) >> MIN_ORDER];
	b->requested -= n; b->allocated -= 1UL << k;
	while (k < MAX_ORDER) {                 /* merge with the buddy while it is free and whole */
		size_t off = blk - b->base, boff = off ^ (1UL << k);
		size_t bi = boff >> MIN_ORDER;
		if (!b->isfree[bi] || b->order[bi] != k) break;
		b_remove(b, k, b->base + boff);
		if (boff < off) blk = b->base + boff;
		k++;
	}
	b_push(b, k, blk);
}
