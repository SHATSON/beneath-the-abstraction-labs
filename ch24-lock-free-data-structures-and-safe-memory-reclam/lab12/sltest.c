/* sltest.c - T threads insert interleaved keys concurrently, then check:
 * every key is present exactly once at level 0, and every level is sorted. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "skiplist.h"

#define PER 400000
static struct skiplist S;
static int T;

static void *worker(void *arg)
{
	long id = (long)arg;
	uint64_t seed = id * 0x9e3779b97f4a7c15ULL + 7;
	for (uint64_t i = 0; i < PER; i++)
		sl_insert(&S, i * T + id + 1, &seed);	/* thread id owns keys id+1, id+1+T, ... */
	return NULL;
}

int main(int argc, char **argv)
{
	T = argc > 1 ? atoi(argv[1]) : 2;
	sl_init(&S);
	pthread_t th[16];
	for (long i = 0; i < T; i++) pthread_create(&th[i], NULL, worker, (void *)i);
	for (int i = 0; i < T; i++) pthread_join(th[i], NULL);
	long count = 0, unsorted = 0, missed = 0;
	for (int l = 0; l < SL_MAXL; l++) {
		struct sl_node *p = S.head->next[l];
		while (p && p->next[l]) {
			if (p->next[l]->key <= p->key) unsorted++;
			p = p->next[l];
		}
	}
	for (struct sl_node *p = S.head->next[0]; p; p = p->next[0]) count++;
	for (uint64_t k = 1; k <= (uint64_t)PER * T; k++) if (!sl_contains(&S, k)) missed++;
	printf("%d threads: %ld keys at level 0 (expected %ld), %ld out-of-order links, %ld lookups missed\n",
	       T, count, (long)PER * T, unsorted, missed);
	return 0;
}
