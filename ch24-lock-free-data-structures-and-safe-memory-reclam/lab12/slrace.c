/* slrace.c - many rounds on a fresh, tiny skip list: 2 threads start together and insert
 * 8 interleaved keys each (odd and even), so their upper-level CASes collide often.
 * Build with -DSL_LEVEL=3 so every node has three levels to link. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include "skiplist.h"

#define ROUNDS 200000
#define KEYS 8
static struct skiplist S;
static pthread_barrier_t bar;

static void *worker(void *arg)
{
	long id = (long)arg;
	uint64_t seed = id + 1;
	for (int r = 0; r < ROUNDS; r++) {
		pthread_barrier_wait(&bar);		/* main has built a fresh list */
		for (uint64_t k = 0; k < KEYS; k++)
			sl_insert(&S, 2 * k + 1 + id, &seed);
		pthread_barrier_wait(&bar);		/* main checks it */
	}
	return NULL;
}

int main(void)
{
	pthread_barrier_init(&bar, NULL, 3);
	pthread_t a, b;
	pthread_create(&a, NULL, worker, (void *)0);
	pthread_create(&b, NULL, worker, (void *)1);
	long bad_rounds = 0, unsorted = 0, missed = 0;
	for (int r = 0; r < ROUNDS; r++) {
		sl_init(&S);				/* the old list leaks; it's small */
		pthread_barrier_wait(&bar);
		pthread_barrier_wait(&bar);
		long u = 0, m = 0;
		for (int l = 0; l < SL_MAXL; l++)
			for (struct sl_node *p = S.head->next[l]; p && p->next[l]; p = p->next[l])
				if (p->next[l]->key <= p->key) u++;
		for (uint64_t k = 1; k <= 2 * KEYS; k++)
			if (!sl_contains(&S, k)) m++;
		unsorted += u; missed += m; bad_rounds += (u || m);
	}
	pthread_join(a, NULL);
	pthread_join(b, NULL);
	printf("%d rounds: %ld bad, %ld out-of-order links, %ld lookups missed\n", ROUNDS, bad_rounds, unsorted, missed);
	return 0;
}
