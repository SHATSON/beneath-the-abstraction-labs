/* bench.c - lock-free skip list against glibc's tsearch (a red-black tree) under a
 * pthread rwlock. Keys 1..2M, pre-filled with half of them; then a random mix.
 * Usage: ./bench sl|tree THREADS INSERT_PERCENT */
#define _GNU_SOURCE
#include <pthread.h>
#include <search.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "skiplist.h"

#define RANGE 2000000u
#define SECS 2
static struct skiplist S;
static void *root;					/* tsearch tree */
static pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER;
static int use_tree, ins_pct;
static atomic_int stop;
static _Atomic long found_total;

static int cmp(const void *a, const void *b)
{
	uint64_t x = (uintptr_t)a, y = (uintptr_t)b;	/* keys stored directly as pointers */
	return x < y ? -1 : x > y;
}

static void *worker(void *arg)
{
	uint64_t x = (uintptr_t)arg * 0x9e3779b97f4a7c15ULL + 1, seed = x, ops = 0;
	long found = 0;
	while (!atomic_load_explicit(&stop, memory_order_relaxed)) {
		for (int i = 0; i < 1000; i++) {
			x ^= x << 13; x ^= x >> 7; x ^= x << 17;
			uint64_t k = x % RANGE + 1;
			int ins = (int)(x >> 40) % 100 < ins_pct;
			if (!use_tree) {
				if (ins) sl_insert(&S, k, &seed);
				else found += sl_contains(&S, k);
			} else if (ins) {
				pthread_rwlock_wrlock(&rw);
				tsearch((void *)(uintptr_t)k, &root, cmp);
				pthread_rwlock_unlock(&rw);
			} else {
				pthread_rwlock_rdlock(&rw);
				found += tfind((void *)(uintptr_t)k, &root, cmp) != NULL;
				pthread_rwlock_unlock(&rw);
			}
		}
		ops += 1000;
	}
	atomic_fetch_add(&found_total, found);
	return (void *)(uintptr_t)ops;
}

int main(int argc, char **argv)
{
	if (argc < 4) { fprintf(stderr, "usage: bench sl|tree THREADS INSERT_PERCENT\n"); return 1; }
	use_tree = !strcmp(argv[1], "tree");
	int nt = atoi(argv[2]);
	ins_pct = atoi(argv[3]);
	sl_init(&S);
	uint64_t seed = 42;
	for (uint64_t k = 1; k <= RANGE; k += 2) {	/* pre-fill the odd keys */
		if (use_tree) tsearch((void *)(uintptr_t)k, &root, cmp);
		else sl_insert(&S, k, &seed);
	}
	pthread_t th[64];
	for (long i = 0; i < nt; i++) pthread_create(&th[i], NULL, worker, (void *)(i + 1));
	struct timespec t = { SECS, 0 };
	nanosleep(&t, NULL);
	atomic_store(&stop, 1);
	uint64_t total = 0;
	for (int i = 0; i < nt; i++) { void *r; pthread_join(th[i], &r); total += (uintptr_t)r; }
	printf("%-4s %d threads, %2d%% inserts: %5.2f M ops/s\n", argv[1], nt, ins_pct, total / 1e6 / SECS);
	return 0;
}
