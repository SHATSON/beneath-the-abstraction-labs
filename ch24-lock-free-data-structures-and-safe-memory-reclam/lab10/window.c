/* window.c - one thread inserts keys 1..N in order; another chases it, looking up the
 * newest key. Count lookups that found the key in its slot while its value was still 0. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include "lfhash.h"

#define N 500000
static struct lfhash H;
static _Atomic uint64_t last;			/* highest key whose put has started */

static void *writer(void *arg)
{
	(void)arg;
	for (uint64_t k = 1; k <= N; k++) {
		atomic_store(&last, k);
		lf_put(&H, k, k);
	}
	return NULL;
}

int main(void)
{
	pthread_t w;
	pthread_create(&w, NULL, writer, NULL);
	long found = 0, key_no_value = 0, absent = 0;
	uint64_t k;
	while ((k = atomic_load(&last)) < N) {
		struct lf_slot *s = lf_find(&H, k, 0);
		if (!s) { absent++; continue; }
		found++;
		if (atomic_load_explicit(&s->value, memory_order_acquire) == 0) key_no_value++;
	}
	pthread_join(w, NULL);
	printf("lookups: %ld key absent, %ld found, %ld of those with value still 0\n", absent, found, key_no_value);
	return 0;
}
