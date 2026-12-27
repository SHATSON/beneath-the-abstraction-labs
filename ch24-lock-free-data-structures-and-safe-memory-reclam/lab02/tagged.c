/* tagged.c - the Treiber stack with a tagged top: a node index in the low 32 bits and a
 * modification counter in the high 32 bits, swapped together in one 64-bit CAS.
 * Every successful push or pop increments the tag, so a top that went A -> B -> A
 * has a different tag and a stale CAS fails.
 * Usage: ./tagged untagged|tagged THREADS */
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define NODES 64
#define NIL 0xffffffffu				/* "no node" */

static struct { uint32_t next; } pool[NODES];	/* nodes live in an array: indices, not pointers */
static _Atomic uint64_t top;			/* (tag << 32) | index */
static int use_tag;
static long iters = 1000000;

static inline uint32_t idx(uint64_t t) { return (uint32_t)t; }
static inline uint64_t make(uint32_t tag, uint32_t i) { return (uint64_t)tag << 32 | i; }
static inline uint32_t newtag(uint64_t t) { return use_tag ? (uint32_t)(t >> 32) + 1 : 0; }

static void push(uint32_t n)
{
	uint64_t old = atomic_load_explicit(&top, memory_order_relaxed);
	do	/* atomic, because a stale pop may read this field concurrently */
		__atomic_store_n(&pool[n].next, idx(old), __ATOMIC_RELAXED);
	while (!atomic_compare_exchange_weak_explicit(&top, &old, make(newtag(old), n),
						      memory_order_release, memory_order_relaxed));
}

static uint32_t pop(void)
{
	uint64_t old = atomic_load_explicit(&top, memory_order_acquire);
	uint64_t next;
	do {
		if (idx(old) == NIL) return NIL;
		/* this read can race with a push that rewrites pool[].next after another
		 * thread popped the node; the CAS below then fails, so the value is unused */
		next = make(newtag(old), __atomic_load_n(&pool[idx(old)].next, __ATOMIC_RELAXED));
	} while (!atomic_compare_exchange_weak_explicit(&top, &old, next,
							memory_order_acquire, memory_order_acquire));
	return idx(old);
}

static void *worker(void *arg)
{
	(void)arg;
	for (long i = 0; i < iters; i++) {
		uint32_t n = pop();
		if (n != NIL) push(n);
	}
	return NULL;
}

int main(int argc, char **argv)
{
	use_tag = argc > 1 && !strcmp(argv[1], "tagged");
	int nt = argc > 2 ? atoi(argv[2]) : 4;
	atomic_store(&top, make(0, NIL));
	for (uint32_t i = 0; i < NODES; i++) push(i);
	pthread_t t[16];
	struct timespec a, b;
	clock_gettime(CLOCK_MONOTONIC, &a);
	for (int i = 0; i < nt; i++) pthread_create(&t[i], NULL, worker, NULL);
	for (int i = 0; i < nt; i++) pthread_join(t[i], NULL);
	clock_gettime(CLOCK_MONOTONIC, &b);
	int seen[NODES] = { 0 }, count = 0, dup = 0;
	for (uint32_t p = idx(atomic_load(&top)); p != NIL && count <= 2 * NODES; p = pool[p].next, count++)
		if (seen[p]++) dup++;
	int missing = 0;
	for (int i = 0; i < NODES; i++) missing += !seen[i];
	double s = b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9;
	printf("%-8s %d threads: %d reachable, %d missing, %d duplicates%s; tag now %u; %.2f M pop+push/s\n",
	       use_tag ? "tagged" : "untagged", nt, count, missing, dup, count > 2 * NODES ? " (cycle)" : "",
	       (unsigned)(atomic_load(&top) >> 32), nt * iters / s / 1e6);
	return missing || dup;
}
