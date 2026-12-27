/* qtest.c - P producers each enqueue N tagged values; C consumers dequeue until all
 * are taken. Checks: every value exactly once (by sum and count), and per-producer
 * FIFO order as seen by each consumer.
 * Usage: ./qtest PRODUCERS CONSUMERS N */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "msq.h"

static struct msq q;
static int np, nc;
static long n;
static atomic_long taken, order_errors, sum;

static void *producer(void *arg)
{
	long id = (long)arg;
	for (long i = 1; i <= n; i++)
		msq_enqueue(&q, id << 32 | i);	/* producer id in the high bits, sequence in the low */
	return NULL;
}

static void *consumer(void *arg)
{
	(void)arg;
	long last[64] = { 0 }, v, local = 0, total = (long)np * n;
	while (atomic_load_explicit(&taken, memory_order_relaxed) < total) {
		if (!msq_dequeue(&q, &v)) continue;
		atomic_fetch_add(&taken, 1);
		long id = v >> 32, seq = v & 0xffffffff;
		if (seq <= last[id]) atomic_fetch_add(&order_errors, 1);	/* FIFO per producer */
		last[id] = seq;
		local += seq;
	}
	atomic_fetch_add(&sum, local);
	return NULL;
}

int main(int argc, char **argv)
{
	np = argc > 1 ? atoi(argv[1]) : 2;
	nc = argc > 2 ? atoi(argv[2]) : 2;
	n = argc > 3 ? atol(argv[3]) : 1000000;
	msq_init(&q);
	pthread_t t[64];
	struct timespec a, b;
	clock_gettime(CLOCK_MONOTONIC, &a);
	for (long i = 0; i < np; i++) pthread_create(&t[i], NULL, producer, (void *)i);
	for (long i = 0; i < nc; i++) pthread_create(&t[np + i], NULL, consumer, NULL);
	for (int i = 0; i < np + nc; i++) pthread_join(t[i], NULL);
	clock_gettime(CLOCK_MONOTONIC, &b);
	long expect = np * (n * (n + 1) / 2);
	double s = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
	printf("%dP/%dC x %ld: taken %ld, sum %s, %ld order errors, %.2f M items/s\n",
	       np, nc, n, (long)taken, sum == expect ? "correct" : "WRONG", (long)order_errors,
	       np * n / s / 1e6);
	return sum != expect || order_errors;
}
