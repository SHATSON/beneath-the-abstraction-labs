/* peterson.c - Peterson's mutual-exclusion algorithm for two threads, checked by GenMC.
 * By default every access is seq_cst (correct); -DWEAK uses release stores and
 * acquire loads instead (the tempting "cheaper" version). */
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>

#ifndef WEAK
#define ST memory_order_seq_cst
#define LD memory_order_seq_cst
#else
#define ST memory_order_release
#define LD memory_order_acquire
#endif

atomic_int flag[2], turn;
atomic_int in_cs;				/* how many threads are in the critical section */

static void *thread(void *arg)
{
	int me = (int)(long)arg, other = 1 - me;
	atomic_store_explicit(&flag[me], 1, ST);	/* I want in */
	atomic_store_explicit(&turn, other, ST);	/* but you go first */
	while (atomic_load_explicit(&flag[other], LD) && atomic_load_explicit(&turn, LD) == other)
		;					/* wait while you want in and it is your turn */
	/* critical section */
	int n = atomic_fetch_add_explicit(&in_cs, 1, memory_order_relaxed);
	assert(n == 0);					/* nobody else is inside */
	atomic_fetch_sub_explicit(&in_cs, 1, memory_order_relaxed);
	atomic_store_explicit(&flag[me], 0, ST);	/* leave */
	return NULL;
}

int main(void)
{
	pthread_t a, b;
	pthread_create(&a, NULL, thread, (void *)0L);
	pthread_create(&b, NULL, thread, (void *)1L);
	pthread_join(a, NULL);
	pthread_join(b, NULL);
	return 0;
}
