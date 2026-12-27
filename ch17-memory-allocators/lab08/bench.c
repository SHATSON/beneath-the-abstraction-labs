/* bench.c: alloc/free throughput with 1 and 2 threads, for three allocators */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "tc.h"

#define LIVE 1000
#define OPS 5000000
static int which;                            /* 0 locked, 1 cached, 2 glibc malloc */
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

static void *A(void) { return which == 0 ? locked_alloc() : which == 1 ? cached_alloc() : malloc(OBJ); }
static void F(void *o) { if (which == 0) locked_free(o); else if (which == 1) cached_free(o); else free(o); }

static void *worker(void *arg)               /* each thread keeps LIVE objects and churns them */
{
	void *mine[LIVE]; unsigned r = (unsigned)(size_t)arg;
	for (int i = 0; i < LIVE; i++) mine[i] = A();
	for (int i = 0; i < OPS; i++) {
		r = r * 1103515245 + 12345; int k = (r >> 8) % LIVE;
		F(mine[k]); mine[k] = A(); *(char *)mine[k] = 1;
	}
	for (int i = 0; i < LIVE; i++) F(mine[i]);
	return NULL;
}

int main(void)
{
	const char *name[] = { "global lock", "thread cache", "glibc malloc" };
	for (which = 0; which < 3; which++)
		for (int nt = 1; nt <= 2; nt++) {
			pthread_t t[2]; double t0 = now();
			for (int i = 0; i < nt; i++) pthread_create(&t[i], NULL, worker, (void *)(size_t)(i + 1));
			for (int i = 0; i < nt; i++) pthread_join(t[i], NULL);
			double el = now() - t0;
			printf("%-13s %d thread%s: %6.1f M ops/s in total (%5.1f ns per alloc+free pair per thread)\n",
			       name[which], nt, nt > 1 ? "s" : " ", nt * OPS / el / 1e6, el / OPS * 1e9);
		}
	return 0;
}
