/* deque.h - Chase-Lev work-stealing deque in C11, following the orderings of
 * Le, Pop, Cohen and Zappa Nardelli (PPoPP 2013), with a fixed-size ring (no resizing).
 * The owner pushes and takes at the bottom; thieves steal from the top. */
#include <stdatomic.h>
#include <stddef.h>
#include <stdlib.h>

#define DQ_CAP (1 << 16)
#define DQ_EMPTY ((void *)0)
#define DQ_ABORT ((void *)1)

struct deque {
	_Atomic long top, bottom;
	char pad[64];				/* keep the thieves' line apart from the ring */
	_Atomic(void *) buf[DQ_CAP];
};

static void dq_push(struct deque *q, void *x)
{
	long b = atomic_load_explicit(&q->bottom, memory_order_relaxed);
	long t = atomic_load_explicit(&q->top, memory_order_acquire);
	if (b - t >= DQ_CAP) abort();		/* full: a real deque would grow here */
	atomic_store_explicit(&q->buf[b & (DQ_CAP - 1)], x, memory_order_relaxed);
	atomic_thread_fence(memory_order_release);
	atomic_store_explicit(&q->bottom, b + 1, memory_order_relaxed);
}

static void *dq_take(struct deque *q)
{
	long b = atomic_load_explicit(&q->bottom, memory_order_relaxed) - 1;
	atomic_store_explicit(&q->bottom, b, memory_order_relaxed);
#ifndef NO_FENCE
	atomic_thread_fence(memory_order_seq_cst);	/* store bottom, then load top: needs a full fence */
#endif
	long t = atomic_load_explicit(&q->top, memory_order_relaxed);
	void *x = DQ_EMPTY;
	if (t <= b) {
		x = atomic_load_explicit(&q->buf[b & (DQ_CAP - 1)], memory_order_relaxed);
		if (t == b) {			/* last item: race the thieves for it */
			if (!atomic_compare_exchange_strong_explicit(&q->top, &t, t + 1,
					memory_order_seq_cst, memory_order_relaxed))
				x = DQ_EMPTY;		/* a thief got it */
			atomic_store_explicit(&q->bottom, b + 1, memory_order_relaxed);
		}
	} else {
		atomic_store_explicit(&q->bottom, b + 1, memory_order_relaxed);
	}
	return x;
}

static void *dq_steal(struct deque *q)
{
	long t = atomic_load_explicit(&q->top, memory_order_acquire);
	atomic_thread_fence(memory_order_seq_cst);
	long b = atomic_load_explicit(&q->bottom, memory_order_acquire);
	if (t >= b)
		return DQ_EMPTY;
	void *x = atomic_load_explicit(&q->buf[t & (DQ_CAP - 1)], memory_order_relaxed);
	if (!atomic_compare_exchange_strong_explicit(&q->top, &t, t + 1,
			memory_order_seq_cst, memory_order_relaxed))
		return DQ_ABORT;		/* lost the race to another thief or the owner */
	return x;
}
