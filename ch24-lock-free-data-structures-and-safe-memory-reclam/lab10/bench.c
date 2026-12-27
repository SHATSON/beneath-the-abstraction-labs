/* bench.c - the lock-free map against the same table under one mutex, one rwlock,
 * and 256 striped mutexes. Usage: ./bench lf|mutex|rwlock|striped THREADS PUT_PERCENT */
#define _GNU_SOURCE
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "lfhash.h"

#define KEYS 500000u			/* about 48% load factor */
#define SECS 2

static struct lfhash H;
static int mode, put_pct;
static pthread_mutex_t big = PTHREAD_MUTEX_INITIALIZER;
static pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER;
static pthread_mutex_t stripe[256];
static atomic_int stop;
static _Atomic uint64_t sink;		/* get results go here so the compiler keeps the gets */
enum { LF, MUTEX, RWLOCK, STRIPED };

static uint64_t get(uint64_t k)
{
	uint64_t v;
	switch (mode) {
	case MUTEX: pthread_mutex_lock(&big); v = lf_get(&H, k); pthread_mutex_unlock(&big); return v;
	case RWLOCK: pthread_rwlock_rdlock(&rw); v = lf_get(&H, k); pthread_rwlock_unlock(&rw); return v;
	case STRIPED: { pthread_mutex_t *m = &stripe[lf_mix(k) & 255];
		pthread_mutex_lock(m); v = lf_get(&H, k); pthread_mutex_unlock(m); return v; }
	default: return lf_get(&H, k);
	}
}
static void put(uint64_t k, uint64_t v)
{
	switch (mode) {
	case MUTEX: pthread_mutex_lock(&big); lf_put(&H, k, v); pthread_mutex_unlock(&big); return;
	case RWLOCK: pthread_rwlock_wrlock(&rw); lf_put(&H, k, v); pthread_rwlock_unlock(&rw); return;
	case STRIPED: { pthread_mutex_t *m = &stripe[lf_mix(k) & 255];
		pthread_mutex_lock(m); lf_put(&H, k, v); pthread_mutex_unlock(m); return; }
	default: lf_put(&H, k, v);
	}
}

static void *worker(void *arg)
{
	uint64_t x = (uintptr_t)arg * 0x9e3779b97f4a7c15ULL + 1, ops = 0, sum = 0;
	while (!atomic_load_explicit(&stop, memory_order_relaxed)) {
		for (int i = 0; i < 1000; i++) {
			x ^= x << 13; x ^= x >> 7; x ^= x << 17;	/* xorshift64 */
			uint64_t k = x % KEYS + 1;
			if ((int)(x >> 40) % 100 < put_pct) put(k, x | 1);
			else sum += get(k);
		}
		ops += 1000;
	}
	atomic_fetch_add(&sink, sum);
	return (void *)(uintptr_t)ops;
}

int main(int argc, char **argv)
{
	if (argc < 4) { fprintf(stderr, "usage: bench lf|mutex|rwlock|striped THREADS PUT_PERCENT\n"); return 1; }
	const char *names[] = { "lf", "mutex", "rwlock", "striped" };
	for (mode = 0; mode < 4 && strcmp(argv[1], names[mode]); mode++) ;
	int nt = atoi(argv[2]);
	put_pct = atoi(argv[3]);
	for (int i = 0; i < 256; i++) pthread_mutex_init(&stripe[i], NULL);
	for (uint64_t k = 1; k <= KEYS; k++) lf_put(&H, k, k);	/* pre-fill every key */
	pthread_t th[64];
	for (long i = 0; i < nt; i++) pthread_create(&th[i], NULL, worker, (void *)(i + 1));
	struct timespec t = { SECS, 0 };
	nanosleep(&t, NULL);
	atomic_store(&stop, 1);
	uint64_t total = 0;
	for (int i = 0; i < nt; i++) { void *r; pthread_join(th[i], &r); total += (uintptr_t)r; }
	printf("%-8s %d threads, %2d%% puts: %6.1f M ops/s\n", argv[1], nt, put_pct, total / 1e6 / SECS);
	return 0;
}
