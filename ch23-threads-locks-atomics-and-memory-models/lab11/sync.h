/* sync.h - a reusable barrier and a countdown latch built from C11 atomics only.
 * Waiting spins with `pause` and yields the CPU after a while; there are no locks. */
#include <sched.h>
#include <stdatomic.h>

#ifndef YIELD_EVERY
#define YIELD_EVERY 128			/* spins before giving up the CPU */
#endif

static inline void spin_wait_relax(unsigned *n)
{
#ifndef MODEL_CHECK				/* GenMC wants plain spin loops */
#if defined(__x86_64__)
	__builtin_ia32_pause();
#endif
	if (++*n % YIELD_EVERY == 0)
		sched_yield();			/* more threads than CPUs: let the others run */
#else
	(void)n;
#endif
}

/* ---- countdown latch: one-shot; wait() returns once count_down() has been called N times ---- */
struct latch { atomic_int count; };
static inline void latch_init(struct latch *l, int n) { atomic_init(&l->count, n); }
static inline void latch_count_down(struct latch *l)
{
	atomic_fetch_sub_explicit(&l->count, 1, memory_order_release);
}
static inline void latch_wait(struct latch *l)
{
	unsigned n = 0;
	while (atomic_load_explicit(&l->count, memory_order_acquire) > 0)
		spin_wait_relax(&n);
}

/* ---- sense-reversing barrier: reusable for any number of rounds ---- */
struct barrier { atomic_int remaining; atomic_int sense; int n; };
static inline void barrier_init(struct barrier *b, int n)
{
	atomic_init(&b->remaining, n);
	atomic_init(&b->sense, 0);
	b->n = n;
}
/* each thread keeps its own local sense, starting at 0 */
static inline void barrier_wait(struct barrier *b, int *local_sense)
{
	int s = *local_sense = !*local_sense;		/* the sense this round will end with */
	if (atomic_fetch_sub_explicit(&b->remaining, 1, memory_order_acq_rel) == 1) {
		atomic_store_explicit(&b->remaining, b->n, memory_order_relaxed);	/* reset ... */
		atomic_store_explicit(&b->sense, s, memory_order_release);		/* ... then release all */
	} else {
		unsigned n = 0;
		while (atomic_load_explicit(&b->sense, memory_order_acquire) != s)
			spin_wait_relax(&n);
	}
}

/* ---- the naive barrier: a counter and a "go" flag, with no sense; broken when reused ---- */
struct naive_barrier { atomic_int count; atomic_int go; int n; };
static inline void naive_init(struct naive_barrier *b, int n)
{
	atomic_init(&b->count, 0);
	atomic_init(&b->go, 0);
	b->n = n;
}
static inline void naive_wait(struct naive_barrier *b)
{
	if (atomic_fetch_add_explicit(&b->count, 1, memory_order_acq_rel) == b->n - 1) {
		atomic_store_explicit(&b->count, 0, memory_order_relaxed);
		atomic_store_explicit(&b->go, 1, memory_order_release);	/* open the gate */
	} else {
		unsigned n = 0;
		while (!atomic_load_explicit(&b->go, memory_order_acquire))
			spin_wait_relax(&n);
	}
	/* BUG: who closes the gate for the next round? The last thread to leave? Nobody knows. */
	atomic_store_explicit(&b->go, 0, memory_order_relaxed);
}
