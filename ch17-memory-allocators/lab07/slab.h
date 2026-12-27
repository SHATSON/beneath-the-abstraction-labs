/* slab.h: a slab allocator for one object type, after Bonwick (1994).
 *
 * A cache hands out objects of one size. It gets memory in slabs (here 64 KiB,
 * aligned to 64 KiB), each holding as many objects as fit after a small slab
 * header. A slab is full, partial or empty; allocation takes from a partial slab
 * first, so memory stays dense. Free finds an object's slab by rounding its
 * address down. A constructor runs once per object when its slab is created, not
 * on every allocation, so objects come back already initialised.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/mman.h>

#define SLAB_SIZE (64 * 1024)

struct slab {
	struct slab *next, *prev;           /* on the cache's partial or full list */
	void *free;                         /* free objects in this slab, linked through themselves */
	unsigned inuse;
	struct cache *cache;
};

struct cache {
	size_t size;                        /* object size, rounded up to 16 */
	unsigned per_slab;
	struct slab *partial, *full;        /* empty slabs are returned at once (keep_empty: up to 1) */
	struct slab *empty;
	void (*ctor)(void *);
	size_t slabs;                       /* currently allocated */
	int use_magazine;                   /* keep the last freed objects in a small LIFO stack */
	int nmag; void *mag[32];
};

static inline void s_unlink(struct slab **list, struct slab *s)
{
	if (s->prev) s->prev->next = s->next; else *list = s->next;
	if (s->next) s->next->prev = s->prev;
}
static inline void s_push(struct slab **list, struct slab *s)
{
	s->prev = NULL; s->next = *list; if (*list) (*list)->prev = s; *list = s;
}

static inline void cache_init(struct cache *c, size_t size, void (*ctor)(void *))
{
	c->size = (size + 15) & ~(size_t)15;
	c->per_slab = (SLAB_SIZE - ((sizeof(struct slab) + 15) & ~15UL)) / c->size;
	c->partial = c->full = c->empty = NULL; c->ctor = ctor; c->slabs = 0;
	c->use_magazine = 0; c->nmag = 0;
}

static struct slab *slab_new(struct cache *c)
{
	/* mmap twice the size and trim, to get a 64 KiB-aligned slab */
	char *m = mmap(NULL, 2 * SLAB_SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	char *a = (char *)(((uintptr_t)m + SLAB_SIZE - 1) & ~(uintptr_t)(SLAB_SIZE - 1));
	if (a > m) munmap(m, a - m);
	munmap(a + SLAB_SIZE, m + 2 * SLAB_SIZE - (a + SLAB_SIZE));
	struct slab *s = (struct slab *)a;
	s->cache = c; s->inuse = 0; s->free = NULL;
	char *obj = a + ((sizeof(struct slab) + 15) & ~15UL);
	for (unsigned i = 0; i < c->per_slab; i++, obj += c->size) {
		if (c->ctor) c->ctor(obj);
		*(void **)obj = s->free; s->free = obj;
	}
	c->slabs++;
	return s;
}

static inline void *cache_alloc(struct cache *c)
{
	if (c->nmag) return c->mag[--c->nmag];   /* most recently freed: still in the CPU cache */
	struct slab *s = c->partial;
	if (!s) {
		if (c->empty) { s = c->empty; c->empty = NULL; }
		else s = slab_new(c);
		s_push(&c->partial, s);
	}
	void *o = s->free; s->free = *(void **)o; s->inuse++;
	if (!s->free) { s_unlink(&c->partial, s); s_push(&c->full, s); }
	return o;
}

/* The object must be returned in its constructed state: the next user gets it as is.
 * Our free-list link overwrites the first 8 bytes, so constructors must not rely on them. */
static inline void cache_free(struct cache *c, void *o)
{
	if (c->use_magazine && c->nmag < 32) { c->mag[c->nmag++] = o; return; }
	struct slab *s = (struct slab *)((uintptr_t)o & ~(uintptr_t)(SLAB_SIZE - 1));
	if (!s->free) { s_unlink(&c->full, s); s_push(&c->partial, s); }
	*(void **)o = s->free; s->free = o; s->inuse--;
	if (s->inuse == 0) {                 /* empty: keep one spare, give the rest back */
		s_unlink(&c->partial, s);
		if (!c->empty) c->empty = s;
		else { munmap(s, SLAB_SIZE); c->slabs--; }
	}
}
