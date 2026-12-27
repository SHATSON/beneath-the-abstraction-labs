/* history.c - run many tiny concurrent trials on a queue and record, for every
 * operation, its thread, kind, value and invocation/response timestamps.
 * Usage: ./history msq|sharded TRIALS > hist.txt
 * Each trial: 2 producers each enqueue 2 values, 2 consumers each try 2 dequeues
 * (a dequeue may return EMPTY). Output: one line per operation, a blank line per trial. */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "msq.h"

static int sharded;
static struct msq q, sub[2];			/* sub-queues for the sharded version */
static atomic_ulong enq_ticket, deq_ticket;

/* "sharded": a faster-looking queue made of two Michael-Scott queues. Enqueues go
 * round-robin; dequeues start at the queue their ticket names and fall back to the other. */
static void enqueue(long v)
{
	if (!sharded) { msq_enqueue(&q, v); return; }
	msq_enqueue(&sub[atomic_fetch_add(&enq_ticket, 1) & 1], v);
}
static int dequeue(long *v)
{
	if (!sharded) return msq_dequeue(&q, v);
	unsigned long t = atomic_fetch_add(&deq_ticket, 1);
	return msq_dequeue(&sub[t & 1], v) || msq_dequeue(&sub[(t + 1) & 1], v);
}

static long now_ns(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec * 1000000000L + t.tv_nsec;
}

struct rec { int thread; char kind; long value; long inv, res; };
static struct rec log_[16];
static atomic_int nlog;
static pthread_barrier_t start;

static void *thread(void *arg)
{
	long id = (long)arg;
	pthread_barrier_wait(&start);		/* line everyone up to maximise overlap */
	for (int k = 0; k < 2; k++) {
		struct rec r = { .thread = (int)id };
		r.inv = now_ns();
		if (id < 2) {
			r.kind = 'E';
			r.value = id * 10 + k + 1;	/* 1, 2 from thread 0; 11, 12 from thread 1 */
			enqueue(r.value);
		} else {
			r.kind = 'D';
			long v;
			r.value = dequeue(&v) ? v : -1;	/* -1 means EMPTY */
		}
		r.res = now_ns();
		log_[atomic_fetch_add(&nlog, 1)] = r;
	}
	return NULL;
}

int main(int argc, char **argv)
{
	sharded = argc > 1 && !strcmp(argv[1], "sharded");
	int trials = argc > 2 ? atoi(argv[2]) : 1000;
	for (int t = 0; t < trials; t++) {
		msq_init(&q); msq_init(&sub[0]); msq_init(&sub[1]);	/* fresh queues; old nodes leak */
		atomic_store(&enq_ticket, 0);
		atomic_store(&deq_ticket, 0);
		atomic_store(&nlog, 0);
		pthread_barrier_init(&start, NULL, 4);
		pthread_t th[4];
		for (long i = 0; i < 4; i++) pthread_create(&th[i], NULL, thread, (void *)i);
		for (int i = 0; i < 4; i++) pthread_join(th[i], NULL);
		pthread_barrier_destroy(&start);
		for (int i = 0; i < atomic_load(&nlog); i++)
			printf("%d %c %ld %ld %ld\n", log_[i].thread, log_[i].kind, log_[i].value, log_[i].inv, log_[i].res);
		printf("\n");
	}
	return 0;
}
