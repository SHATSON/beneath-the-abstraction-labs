/* pooltest.c - submit many small tasks, check the result, measure the overhead */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "pool.h"

#define N 200000
static long out[N];
static long work;			/* extra computation per task, from argv[2] */

static long compute(long i)
{
	unsigned long x = i;
	for (long k = 0; k < work; k++)	/* a little arithmetic the compiler cannot skip */
		x = x * 6364136223846793005UL + 1442695040888963407UL;
	return (long)(x >> 1) + i * i;
}

static void task(void *arg)		/* each task writes only its own slot */
{
	long i = (long)arg;
	out[i] = compute(i);
}

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
	int nt = argc > 1 ? atoi(argv[1]) : 4;
	work = argc > 2 ? atol(argv[2]) : 0;
	struct pool p;
	pool_init(&p, nt);
	double t0 = now();
	for (long i = 0; i < N; i++)
		pool_submit(&p, task, (void *)i);
	pool_wait(&p);
	double t1 = now();
	long sum = 0, expect = 0;
	for (long i = 0; i < N; i++) {
		sum += out[i];
		expect += compute(i);
	}
	pool_destroy(&p);
	printf("%d workers, work %4ld: %d tasks in %.3f s (%.2f us per task), sum %s\n",
	       nt, work, N, t1 - t0, (t1 - t0) / N * 1e6, sum == expect ? "correct" : "WRONG");
	return sum != expect;
}
