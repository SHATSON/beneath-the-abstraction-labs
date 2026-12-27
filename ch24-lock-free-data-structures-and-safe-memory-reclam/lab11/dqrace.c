/* dqrace.c - aim the owner and a thief at the last item, over and over.
 * The owner pushes K items and takes them back; the thief steals nonstop.
 * Every item must be received exactly once. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include "deque.h"

#define N 6000000
#ifndef K
#define K 1				/* items pushed per round */
#endif
static struct deque Q;
static _Atomic unsigned char got[N + 2];
static _Atomic int done;

static void *thief(void *arg)
{
	(void)arg;
	while (!atomic_load_explicit(&done, memory_order_relaxed)) {
		void *x = dq_steal(&Q);
		if (x != DQ_EMPTY && x != DQ_ABORT) atomic_fetch_add(&got[(long)x], 1);
	}
	return NULL;
}

int main(void)
{
	pthread_t t;
	pthread_create(&t, NULL, thief, NULL);
	for (long i = 2; i < N + 2; i += K) {	/* items 2..N+1: never EMPTY (0) or ABORT (1) */
		for (long j = 0; j < K; j++) dq_push(&Q, (void *)(i + j));
		for (long j = 0; j < K; j++) {
			void *x = dq_take(&Q);
			if (x != DQ_EMPTY) atomic_fetch_add(&got[(long)x], 1);
		}
	}
	atomic_store(&done, 1);
	pthread_join(t, NULL);
	long lost = 0, twice = 0, by_thief_or_owner = 0;
	for (long i = 2; i < N + 2; i++) {
		int g = atomic_load(&got[i]);
		if (g == 0) lost++; else if (g > 1) twice++; else by_thief_or_owner++;
	}
	printf("%d items: %ld received once, %ld received twice, %ld lost\n", N, by_thief_or_owner, twice, lost);
	return 0;
}
