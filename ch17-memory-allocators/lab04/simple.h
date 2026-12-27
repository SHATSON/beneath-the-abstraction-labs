/* simple.h: a bump (arena) allocator and a fixed-size pool allocator */
#include <stddef.h>
#include <stdint.h>
#include <sys/mman.h>

/* ---- bump: hand out memory by moving a pointer; free everything at once ---- */
struct bump { char *base, *next, *end; };

static inline int bump_init(struct bump *b, size_t size)
{
	b->base = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
	if (b->base == MAP_FAILED) return -1;
	b->next = b->base; b->end = b->base + size;
	return 0;
}
static inline void *bump_alloc(struct bump *b, size_t n)
{
	char *p = (char *)(((uintptr_t)b->next + 15) & ~(uintptr_t)15);   /* 16-byte alignment */
	if (p + n > b->end) return NULL;
	b->next = p + n;
	return p;
}
static inline void bump_reset(struct bump *b) { b->next = b->base; }   /* "free" everything */

/* ---- pool: equal-sized slots; free slots form a linked list threaded through themselves ---- */
struct pool { size_t size; void *free; struct bump backing; };

static inline int pool_init(struct pool *p, size_t objsize, size_t max_objects)
{
	p->size = objsize < sizeof(void *) ? sizeof(void *) : (objsize + 15) & ~(size_t)15;
	p->free = NULL;
	return bump_init(&p->backing, p->size * max_objects);
}
static inline void *pool_alloc(struct pool *p)
{
	void *o = p->free;
	if (o) { p->free = *(void **)o; return o; }      /* reuse a freed slot */
	return bump_alloc(&p->backing, p->size);          /* or carve a new one */
}
static inline void pool_free(struct pool *p, void *o) { *(void **)o = p->free; p->free = o; }
