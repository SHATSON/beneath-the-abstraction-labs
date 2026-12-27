/* wsfib.c - fib(n) on a work-stealing pool that counts subtrees, not tasks.
 * pending = number of subtrees not yet finished. A worker owns the subtrees it started
 * (worker 0 owns the root; a thief owns each task it steals). It hands its count back
 * only when its deque is empty and it is running nothing, so pending > 0 while any
 * task exists. A thief reserves +1 *before* stealing, so a stolen task is never uncounted.
 * Usage: ./wsfib N WORKERS CUTOFF */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <time.h>
#include "deque.h"

#define MAXW 16
static struct deque Q[MAXW];
static struct { long result, owned; char pad[48]; } my[MAXW] __attribute__((aligned(64)));
static int W, CUTOFF;
static struct { _Atomic long n; char pad[56]; } pending_ __attribute__((aligned(64)));
#define pending pending_.n
static _Atomic long steals;

static long fib_seq(long n) { return n < 2 ? n : fib_seq(n - 1) + fib_seq(n - 2); }

static void run(int me, long n)
{
	if (n < CUTOFF) {
		my[me].result += fib_seq(n);
	} else {			/* no shared counter touched here: the common path is private */
		dq_push(&Q[me], (void *)(n - 1 + 2));
		dq_push(&Q[me], (void *)(n - 2 + 2));
	}
}

static void *worker(void *arg)
{
	int me = (int)(long)arg;
	unsigned seed = me * 2654435761u + 1;
	for (;;) {
		void *x = dq_take(&Q[me]);
		if (x == DQ_EMPTY) {
			if (my[me].owned) {		/* everything I started is finished or stolen */
				atomic_fetch_sub(&pending, my[me].owned);
				my[me].owned = 0;
			}
			if (atomic_load(&pending) == 0) break;
			seed = seed * 1103515245 + 12345;
			int v = (seed >> 16) % W;
			if (v == me) continue;
			atomic_fetch_add(&pending, 1);	/* reserve before taking the task */
			x = dq_steal(&Q[v]);
			if (x == DQ_EMPTY || x == DQ_ABORT) {
				atomic_fetch_sub(&pending, 1);
				continue;
			}
			my[me].owned = 1;		/* the reservation now counts my new subtree */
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
	my[0].owned = 1;				/* worker 0 owns the root */
	dq_push(&Q[0], (void *)(n + 2));
	pthread_t th[MAXW];
	for (long i = 0; i < W; i++) pthread_create(&th[i], NULL, worker, (void *)i);
	long sum = 0;
	for (int i = 0; i < W; i++) { pthread_join(th[i], NULL); sum += my[i].result; }
	clock_gettime(CLOCK_MONOTONIC, &b);
	printf("fib(%ld) = %ld (%s) workers %d cutoff %d: %.3f s, %ld steals\n",
	       n, sum, sum == fib_seq(n) ? "ok" : "WRONG", W, CUTOFF,
	       (b.tv_sec - a.tv_sec) + (b.tv_nsec - a.tv_nsec) / 1e9, atomic_load(&steals));
	return 0;
}
