/* bar_genmc.c - two threads, three barrier episodes, checked by GenMC.
 * -DNAIVE uses the naive barrier instead of the sense-reversing one. */
#include <assert.h>
#include <pthread.h>
#include "sync.h"

#define N 2
static struct barrier sb;
static struct naive_barrier nb;
static atomic_int slot[N];

static void *worker(void *arg)
{
	int me = (int)(long)arg, sense = 0;
	for (int r = 1; r <= 3; r++) {
		atomic_store_explicit(&slot[me], r, memory_order_relaxed);
#ifdef NAIVE
		naive_wait(&nb);
#else
		barrier_wait(&sb, &sense);
#endif
		for (int i = 0; i < N; i++)	/* everyone has reached round r ... */
			assert(atomic_load_explicit(&slot[i], memory_order_relaxed) >= r);
	}
	return NULL;
}

int main(void)
{
	barrier_init(&sb, N);
	naive_init(&nb, N);
	pthread_t t[N];
	for (long i = 0; i < N; i++)
		pthread_create(&t[i], NULL, worker, (void *)i);
	for (int i = 0; i < N; i++)
		pthread_join(t[i], NULL);
	return 0;
}
