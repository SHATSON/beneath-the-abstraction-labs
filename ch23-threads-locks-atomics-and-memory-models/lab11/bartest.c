/* bartest.c - phases separated by barriers: in phase r every thread writes slot[me] = r,
 * waits at the barrier, checks that every slot holds r, and waits again.
 * Usage: ./bartest sense|naive|pthread THREADS ROUNDS */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "sync.h"

static int kind, nt;
static long rounds;
static atomic_long slot[64];
static atomic_long errors;
static struct barrier sb;
static struct naive_barrier nb;
static pthread_barrier_t pb;
static struct latch started;

static void wait_all(int *sense)
{
	switch (kind) {
	case 0: barrier_wait(&sb, sense); break;
	case 1: naive_wait(&nb); break;
	case 2: pthread_barrier_wait(&pb); break;
	}
}

static void *worker(void *arg)
{
	int me = (int)(long)arg, sense = 0;
	latch_count_down(&started);
	for (long r = 1; r <= rounds; r++) {
		atomic_store_explicit(&slot[me], r, memory_order_relaxed);
		wait_all(&sense);			/* everyone has written round r */
		for (int i = 0; i < nt; i++)
			if (atomic_load_explicit(&slot[i], memory_order_relaxed) != r)
				atomic_fetch_add(&errors, 1);
		wait_all(&sense);			/* everyone has checked round r */
	}
	return NULL;
}

int main(int argc, char **argv)
{
	const char *names[] = { "sense", "naive", "pthread" };
	if (argc < 4) { fprintf(stderr, "usage: %s sense|naive|pthread THREADS ROUNDS\n", argv[0]); return 2; }
	kind = -1;
	for (int i = 0; i < 3; i++)
		if (!strcmp(argv[1], names[i])) kind = i;
	nt = atoi(argv[2]);
	rounds = atol(argv[3]);
	barrier_init(&sb, nt);
	naive_init(&nb, nt);
	pthread_barrier_init(&pb, NULL, nt);
	latch_init(&started, nt);
	pthread_t t[64];
	for (long i = 0; i < nt; i++)
		pthread_create(&t[i], NULL, worker, (void *)i);
	latch_wait(&started);			/* the latch: all threads are running */
	struct timespec a, b;
	clock_gettime(CLOCK_MONOTONIC, &a);
	for (int i = 0; i < nt; i++)		/* sleep, not spin: the workers need the CPUs */
		pthread_join(t[i], NULL);
	clock_gettime(CLOCK_MONOTONIC, &b);
	double s = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
	printf("%-7s %d threads, %ld rounds: %.3f s, %.2f us per barrier, %ld errors\n",
	       names[kind], nt, rounds, s, s / (2 * rounds) * 1e6, (long)errors);
	return errors != 0;
}
