/* msq.h - the Michael-Scott lock-free FIFO queue (PODC 1996).
 * head points at a dummy node; the first real value is head->next.
 * Reclamation is left to the caller through the RETIRE(node) macro:
 * by default nodes are leaked (never reused, so neither ABA nor use-after-free). */
#include <stdatomic.h>
#include <stdlib.h>

struct qnode { long value; struct qnode *_Atomic next; };
struct msq { _Alignas(64) struct qnode *_Atomic head; _Alignas(64) struct qnode *_Atomic tail; };

#ifndef RETIRE
#define RETIRE(n) ((void)(n))		/* leak */
#endif
#ifndef PROTECT				/* hazard-pointer hooks, used in Lab 4 */
#define PROTECT(slot, p) (p)
#define CLEAR(slot) ((void)0)
#endif

static void msq_init(struct msq *q)
{
	struct qnode *dummy = calloc(1, sizeof *dummy);
	atomic_init(&q->head, dummy);
	atomic_init(&q->tail, dummy);
}

static void msq_enqueue(struct msq *q, long v)
{
	struct qnode *n = malloc(sizeof *n);
	n->value = v;
	atomic_init(&n->next, NULL);
	for (;;) {
		struct qnode *tail = PROTECT(0, atomic_load_explicit(&q->tail, memory_order_acquire));
		if (tail != atomic_load_explicit(&q->tail, memory_order_acquire)) continue;
		struct qnode *next = atomic_load_explicit(&tail->next, memory_order_acquire);
		if (next) {			/* tail is lagging: help move it forward */
			atomic_compare_exchange_weak_explicit(&q->tail, &tail, next,
							      memory_order_release, memory_order_relaxed);
			continue;
		}
		struct qnode *expected = NULL;	/* link n after the last node ... */
		if (atomic_compare_exchange_weak_explicit(&tail->next, &expected, n,
							  memory_order_release, memory_order_relaxed)) {
			/* ... then try to swing tail to n; if this fails, someone helped */
			atomic_compare_exchange_strong_explicit(&q->tail, &tail, n,
								memory_order_release, memory_order_relaxed);
			CLEAR(0);
			return;
		}
	}
}

/* returns 1 and the value in *v, or 0 if the queue was empty */
static int msq_dequeue(struct msq *q, long *v)
{
	for (;;) {
		struct qnode *head = PROTECT(0, atomic_load_explicit(&q->head, memory_order_acquire));
		if (head != atomic_load_explicit(&q->head, memory_order_acquire)) continue;
		struct qnode *tail = atomic_load_explicit(&q->tail, memory_order_acquire);
		struct qnode *next = PROTECT(1, atomic_load_explicit(&head->next, memory_order_acquire));
		if (head != atomic_load_explicit(&q->head, memory_order_acquire)) continue;
		if (!next) { CLEAR(0); CLEAR(1); return 0; }	/* empty */
		if (head == tail) {		/* tail lagging behind a non-empty queue: help */
			atomic_compare_exchange_weak_explicit(&q->tail, &tail, next,
							      memory_order_release, memory_order_relaxed);
			continue;
		}
		long val = next->value;		/* read before the CAS: after it, next may be freed */
		if (atomic_compare_exchange_weak_explicit(&q->head, &head, next,
							  memory_order_acq_rel, memory_order_relaxed)) {
			*v = val;
			CLEAR(0); CLEAR(1);
			RETIRE(head);		/* the old dummy is ours to dispose of */
			return 1;
		}
	}
}
