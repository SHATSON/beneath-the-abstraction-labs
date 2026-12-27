/* race.c - four threads increment one counter; then three ways to fix it.
 * Usage: ./race racy|mutex|atomic|local [iterations per thread] */
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define NT 4
static long iters = 1000000;
static int mode;

static long counter;				/* modes racy and mutex */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static atomic_long acounter;			/* mode atomic */
static long partial[NT];			/* mode local: one result per thread */

static void *worker(void *arg)
{
	long id = (long)arg;
	switch (mode) {
	case 0:					/* racy: load, add, store, unprotected */
		for (long i = 0; i < iters; i++)
			counter++;
		break;
	case 1:					/* fix 1: a mutex around the increment */
		for (long i = 0; i < iters; i++) {
			pthread_mutex_lock(&lock);
			counter++;
			pthread_mutex_unlock(&lock);
		}
		break;
	case 2:					/* fix 2: an atomic read-modify-write */
		for (long i = 0; i < iters; i++)
			atomic_fetch_add_explicit(&acounter, 1, memory_order_relaxed);
		break;
	case 3: {				/* fix 3: share nothing, combine at the end */
		long n = 0;
		for (long i = 0; i < iters; i++)
			n++;
		partial[id] = n;		/* published to main by pthread_join */
		break;
	}
	}
	return NULL;
}

int main(int argc, char **argv)
{
	const char *names[] = { "racy", "mutex", "atomic", "local" };
	mode = -1;
	for (int i = 0; i < 4; i++)
		if (argc > 1 && !strcmp(argv[1], names[i])) mode = i;
	if (mode < 0) { fprintf(stderr, "usage: %s racy|mutex|atomic|local [iters]\n", argv[0]); return 2; }
	if (argc > 2) iters = atol(argv[2]);

	pthread_t t[NT];
	struct timespec a, b;
	clock_gettime(CLOCK_MONOTONIC, &a);
	for (long i = 0; i < NT; i++)
		pthread_create(&t[i], NULL, worker, (void *)i);
	for (int i = 0; i < NT; i++)
		pthread_join(t[i], NULL);
	clock_gettime(CLOCK_MONOTONIC, &b);

	long total = mode == 2 ? atomic_load(&acounter) : counter;
	if (mode == 3)
		for (int i = 0; i < NT; i++) total += partial[i];
	double s = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
	printf("%-6s: total %8ld of %ld (%5.1f%% lost) in %.3f s, %.1f ns per increment\n", names[mode],
	       total, NT * iters, 100.0 * (NT * iters - total) / (NT * iters), s, s / (NT * iters) * 1e9);
	return total != NT * iters;
}
