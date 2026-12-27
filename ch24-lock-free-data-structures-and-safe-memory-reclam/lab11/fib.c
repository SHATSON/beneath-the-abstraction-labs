/* fib.c - count the leaves of the fib(n) call tree with a work-stealing pool.
 * A task is a number n encoded as a pointer (n + 2, so it is never EMPTY or ABORT).
 * Below CUTOFF a task runs sequentially; above it, it pushes fib(n-1) and fib(n-2).
 * Usage: ./fib N WORKERS CUTOFF */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include "deque.h"

#define MAXW 16
static struct deque Q[MAXW];
static int W, CUTOFF;
static _Atomic long pending;			/* tasks pushed but not yet finished */
static _Atomic long steals, aborts;
static long result[MAXW];

static long fib_seq(long n) { return n < 2 ? n : fib_seq(n - 1) + fib_seq(n - 2); }

static void run(int me, long n)
{
	if (n < CUTOFF) {
		result[me] += fib_seq(n);
	} else {
		atomic_fetch_add(&pending, 2);
		dq_push(&Q[me], (void *)(n - 1 + 2));
		dq_push(&Q[me], (void *)(n - 2 + 2));
	}
	atomic_fetch_sub(&pending, 1);
}

static void *worker(void *arg)
{
	int me = (int)(long)arg;
	unsigned seed = me * 2654435761u + 1;
	while (atomic_load(&pending) > 0) {
		void *x = dq_take(&Q[me]);
		if (x == DQ_EMPTY) {			/* own deque empty: steal from a random victim */
			seed = seed * 1103515245 + 12345;
			int v = (seed >> 16) % W;
			if (v == me) continue;
			x = dq_steal(&Q[v]);
			if (x == DQ_ABORT) { atomic_fetch_add(&aborts, 1); continue; }
			if (x == DQ_EMPTY) continue;
			atomic_fetch_add(&steals, 1);
		}
		run(me, (long)x - 2);
	}
	return NULL;
}

int main(int argc, char **argv)
{
	long n = argc > 1 ? atol(argv[1]) : 40;
	W = argc > 2 ? atoi(argv[2]) : 2;
	CUTOFF = argc > 3 ? atoi(argv[3]) : 20;
	struct timespec a, b;
	clock_gettime(CLOCK_MONOTONIC, &a);
	atomic_store(&pending, 1);
	dq_push(&Q[0], (void *)(n + 2));
	pthread_t th[MAXW];
	for (long i = 0; i < W; i++) pthread_create(&th[i], NULL, worker, (void *)i);
	long sum = 0;
	for (int i = 0; i < W; i++) { pthread_join(th[i], NULL); sum += result[i]; }
	clock_gettime(CLOCK_MONOTONIC, &b);
	printf("fib(%ld) = %ld (%s) workers %d cutoff %d: %.3f s, %ld steals, %ld aborted steals\n",
	       n, sum, sum == fib_seq(n) ? "ok" : "WRONG", W, CUTOFF,
	       (b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) / 1e9, atomic_load(&steals), atomic_load(&aborts));
	return 0;
}
