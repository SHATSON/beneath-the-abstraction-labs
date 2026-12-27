/* race.c - 2 threads put the same fresh keys at the same moment, many rounds.
 * Afterwards, count keys that occupy more than one slot. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include "lfhash.h"

#define ROUNDS 200000
static struct lfhash H;
static pthread_barrier_t bar;

static void *worker(void *arg)
{
	for (uint64_t r = 1; r <= ROUNDS; r++) {
		pthread_barrier_wait(&bar);		/* both threads start each key together */
		lf_put(&H, r, r * 2 + (uintptr_t)arg);
	}
	return NULL;
}

int main(void)
{
	pthread_t a, b;
	pthread_barrier_init(&bar, NULL, 2);
	pthread_create(&a, NULL, worker, (void *)0);
	pthread_create(&b, NULL, worker, (void *)1);
	pthread_join(a, NULL);
	pthread_join(b, NULL);
	static unsigned char seen[ROUNDS + 1];
	long dup = 0, slots = 0;
	for (uint32_t i = 0; i < LF_CAP; i++) {
		uint64_t k = atomic_load(&H.s[i].key);
		if (!k) continue;
		slots++;
		if (seen[k]++) dup++;
	}
	printf("%d keys, %ld occupied slots, %ld duplicate keys\n", ROUNDS, slots, dup);
	return 0;
}
