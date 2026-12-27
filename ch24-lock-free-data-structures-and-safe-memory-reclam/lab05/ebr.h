/* ebr.h - epoch-based reclamation (after K. Fraser, "Practical lock-freedom", 2004).
 * Threads announce the global epoch when they start an operation. A node retired in
 * epoch e is freed once the global epoch reaches e + 2: by then every thread that could
 * have seen the node has finished the operation in which it saw it. */
#include <stdatomic.h>
#include <stdlib.h>

#define EBR_MAXT 64
#define EBR_ACTIVE 1u

struct limbo { unsigned long epoch; long n, cap; void **items; };

static atomic_ulong ebr_epoch = 2;		/* even numbers; bit 0 is the ACTIVE flag */
static atomic_ulong ebr_local[EBR_MAXT];	/* epoch | ACTIVE while inside an operation */
static atomic_int ebr_nthreads;
static atomic_long ebr_freed, ebr_advances;
static _Thread_local int ebr_tid = -1;
static _Thread_local struct limbo ebr_bag[3];
static _Thread_local long ebr_count;

static void ebr_free_bag(struct limbo *b)
{
	for (long i = 0; i < b->n; i++) free(b->items[i]);
	atomic_fetch_add_explicit(&ebr_freed, b->n, memory_order_relaxed);
	b->n = 0;
}

static void ebr_enter(void)
{
	if (ebr_tid < 0) ebr_tid = atomic_fetch_add(&ebr_nthreads, 1);
	/* acquire: pairs with the advancing CAS, which follows the advancer's acquire loads of
	 * every thread's release in ebr_exit; without it, freeing below is not ordered after
	 * other threads' last reads of the nodes */
	unsigned long e = atomic_load_explicit(&ebr_epoch, memory_order_acquire);
	/* seq_cst: our announcement must be visible before we read any shared pointer */
	atomic_store_explicit(&ebr_local[ebr_tid], e | EBR_ACTIVE, memory_order_seq_cst);
	for (int i = 0; i < 3; i++)		/* free our own bags that are two epochs old */
		if (ebr_bag[i].n && ebr_bag[i].epoch + 4 <= e)
			ebr_free_bag(&ebr_bag[i]);
}

static void ebr_exit(void)
{
	atomic_store_explicit(&ebr_local[ebr_tid], 0, memory_order_release);
}

static void ebr_try_advance(void)
{
	unsigned long e = atomic_load_explicit(&ebr_epoch, memory_order_seq_cst);
	int n = atomic_load(&ebr_nthreads);
	for (int t = 0; t < n; t++) {
		unsigned long l = atomic_load_explicit(&ebr_local[t], memory_order_seq_cst);
		if ((l & EBR_ACTIVE) && (l & ~EBR_ACTIVE) != e)
			return;			/* someone is still in an older epoch */
	}
	if (atomic_compare_exchange_strong(&ebr_epoch, &e, e + 2))
		atomic_fetch_add_explicit(&ebr_advances, 1, memory_order_relaxed);
}

/* call only between ebr_enter and ebr_exit */
static void ebr_retire(void *p)
{
	/* tag with the global epoch now, after the node was unlinked, not with the epoch we
	 * entered in: other threads may have entered a later epoch and still hold p */
	unsigned long e = atomic_load_explicit(&ebr_epoch, memory_order_seq_cst);
	struct limbo *b = &ebr_bag[(e / 2) % 3];
	if (b->n && b->epoch != e) {		/* bag still holds an older epoch's nodes */
		if (b->epoch + 4 <= e) ebr_free_bag(b);
	}
	if (b->n == b->cap) {
		b->cap = b->cap ? 2 * b->cap : 64;
		b->items = realloc(b->items, b->cap * sizeof *b->items);
	}
	b->epoch = e;
	b->items[b->n++] = p;
	if (++ebr_count % 64 == 0)
		ebr_try_advance();
}
