#define _GNU_SOURCE
/* sb.c - the store-buffering litmus test on real hardware.
 *   thread 0: x = 1; r0 = y;        thread 1: y = 1; r1 = x;
 * Under sequential consistency r0 == 0 && r1 == 0 is impossible.
 * Usage: ./sb plain|fence|seqcst [iterations] */
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static atomic_int x, y;
static int r0, r1;
static atomic_long go;				/* iteration number each thread may start */
static atomic_long done;			/* how many threads finished this iteration */
static long iters = 2000000;
static int mode;				/* 0 plain, 1 fence, 2 seqcst */

static void pin(int cpu)
{
	cpu_set_t s;
	CPU_ZERO(&s);
	CPU_SET(cpu, &s);
	pthread_setaffinity_np(pthread_self(), sizeof s, &s);
}

static void *side(void *arg)
{
	long me = (long)arg;
	atomic_int *mine = me ? &y : &x, *other = me ? &x : &y;
	int *r = me ? &r1 : &r0;
	pin(me);
	for (long i = 1; i <= iters; i++) {
		while (atomic_load_explicit(&go, memory_order_acquire) < i)
			sched_yield();			/* three threads share two CPUs: let main run */
		if (mode == 2) {
			atomic_store_explicit(mine, 1, memory_order_seq_cst);	/* xchg on x86 */
			*r = atomic_load_explicit(other, memory_order_seq_cst);
		} else {
			atomic_store_explicit(mine, 1, memory_order_relaxed);	/* plain mov */
			if (mode == 1)
				atomic_thread_fence(memory_order_seq_cst);	/* a full barrier */
			*r = atomic_load_explicit(other, memory_order_relaxed);
		}
		atomic_fetch_add_explicit(&done, 1, memory_order_acq_rel);
	}
	return NULL;
}

int main(int argc, char **argv)
{
	const char *names[] = { "plain", "fence", "seqcst" };
	mode = -1;
	for (int i = 0; i < 3; i++)
		if (argc > 1 && !strcmp(argv[1], names[i])) mode = i;
	if (mode < 0) { fprintf(stderr, "usage: %s plain|fence|seqcst [iters]\n", argv[0]); return 2; }
	if (argc > 2) iters = atol(argv[2]);
	pthread_t t[2];
	for (long i = 0; i < 2; i++)
		pthread_create(&t[i], NULL, side, (void *)i);
	long count[4] = { 0 };				/* index r0*2 + r1 */
	for (long i = 1; i <= iters; i++) {
		atomic_store(&x, 0);
		atomic_store(&y, 0);
		atomic_store(&done, 0);
		atomic_store_explicit(&go, i, memory_order_release);	/* start both sides */
		while (atomic_load_explicit(&done, memory_order_acquire) < 2)
			sched_yield();
		count[r0 * 2 + r1]++;
	}
	for (int i = 0; i < 2; i++)
		pthread_join(t[i], NULL);
	printf("%-6s %ld runs: r0=0,r1=0: %ld  r0=0,r1=1: %ld  r0=1,r1=0: %ld  r0=1,r1=1: %ld\n",
	       names[mode], iters, count[0], count[1], count[2], count[3]);
	return 0;
}
