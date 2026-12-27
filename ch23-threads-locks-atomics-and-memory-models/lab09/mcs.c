/* mcs.c - the MCS lock of Lab 5, three threads, checked by GenMC.
 * -DBUG1: the hand-off store in mcs_unlock is relaxed instead of release.
 * -DBUG2: the store linking us behind our predecessor is relaxed instead of release. */
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

#define N 3
#ifdef BUG1
#define HANDOFF memory_order_relaxed
#else
#define HANDOFF memory_order_release
#endif
#ifdef BUG2
#define LINK memory_order_relaxed
#else
#define LINK memory_order_release
#endif

struct mcs_node { struct mcs_node *_Atomic next; atomic_int locked; };
struct mcs_node *_Atomic tail;
struct mcs_node nodes[N];
int counter;					/* ordinary memory, protected by the lock */

static void mcs_lock(struct mcs_node *me)
{
	atomic_store_explicit(&me->next, NULL, memory_order_relaxed);
	atomic_store_explicit(&me->locked, 1, memory_order_relaxed);
	struct mcs_node *prev = atomic_exchange_explicit(&tail, me, memory_order_acq_rel);
	if (!prev) return;
	atomic_store_explicit(&prev->next, me, LINK);
	while (atomic_load_explicit(&me->locked, memory_order_acquire))
		;
}

static void mcs_unlock(struct mcs_node *me)
{
	struct mcs_node *succ = atomic_load_explicit(&me->next, memory_order_acquire);
	if (!succ) {
		struct mcs_node *expected = me;
		if (atomic_compare_exchange_strong_explicit(&tail, &expected, NULL,
							    memory_order_acq_rel, memory_order_relaxed))
			return;
		while (!(succ = atomic_load_explicit(&me->next, memory_order_acquire)))
			;
	}
	atomic_store_explicit(&succ->locked, 0, HANDOFF);
}

static void *thread(void *arg)
{
	struct mcs_node *me = &nodes[(long)arg];
	mcs_lock(me);
	counter++;				/* a data race unless the lock works */
	mcs_unlock(me);
	return NULL;
}

int main(void)
{
	pthread_t t[N];
	for (long i = 0; i < N; i++)
		pthread_create(&t[i], NULL, thread, (void *)i);
	for (int i = 0; i < N; i++)
		pthread_join(t[i], NULL);
	assert(counter == N);
	return 0;
}
