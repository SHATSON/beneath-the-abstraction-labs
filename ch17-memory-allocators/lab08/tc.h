/* tc.h: a fixed-size object allocator, first with one global lock, then with
 * per-thread caches that talk to the global pool in batches. */
#include <pthread.h>
#include <stddef.h>
#include <sys/mman.h>

#define OBJ 64
#define BATCH 32
#define CACHE_MAX (2 * BATCH)

static pthread_mutex_t glock = PTHREAD_MUTEX_INITIALIZER;
static void *gfree;                          /* global free list */
static char *gnext, *gend;                   /* untouched memory to carve */

static void *global_get(void)                /* caller holds glock */
{
	void *o = gfree;
	if (o) { gfree = *(void **)o; return o; }
	if (gnext == gend) {
		gnext = mmap(NULL, 64 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		gend = gnext + (64 << 20);
	}
	o = gnext; gnext += OBJ; return o;
}
static void global_put(void *o) { *(void **)o = gfree; gfree = o; }   /* caller holds glock */

/* ---- version 1: every call takes the global lock ---- */
static inline void *locked_alloc(void) { pthread_mutex_lock(&glock); void *o = global_get(); pthread_mutex_unlock(&glock); return o; }
static inline void locked_free(void *o) { pthread_mutex_lock(&glock); global_put(o); pthread_mutex_unlock(&glock); }

/* ---- version 2: a per-thread stack of objects; the lock is taken once per BATCH ---- */
static __thread void *tstack[CACHE_MAX];
static __thread int tcount;

static inline void *cached_alloc(void)
{
	if (tcount == 0) {                       /* refill half the cache in one trip */
		pthread_mutex_lock(&glock);
		while (tcount < BATCH) tstack[tcount++] = global_get();
		pthread_mutex_unlock(&glock);
	}
	return tstack[--tcount];
}
static inline void cached_free(void *o)
{
	if (tcount == CACHE_MAX) {               /* full: give half back in one trip */
		pthread_mutex_lock(&glock);
		while (tcount > BATCH) global_put(tstack[--tcount]);
		pthread_mutex_unlock(&glock);
	}
	tstack[tcount++] = o;
}
