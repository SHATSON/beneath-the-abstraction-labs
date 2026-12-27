/* bench.c: malloc versus bump versus pool for 32-byte objects */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "simple.h"

#define N 10000000
#define LIVE 100000
static void *ptr[N];
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

int main(void)
{
	double t0;
	/* 1: allocate 10 million objects (writing one byte of each), then free them all */
	t0 = now();
	for (int i = 0; i < N; i++) { ptr[i] = malloc(32); *(char *)ptr[i] = 1; }
	for (int i = 0; i < N; i++) free(ptr[i]);
	printf("10M allocs then frees:  malloc %5.1f ns/pair", (now() - t0) / N * 1e9);
	struct bump b; bump_init(&b, (size_t)N * 48);
	t0 = now();
	for (int i = 0; i < N; i++) { ptr[i] = bump_alloc(&b, 32); *(char *)ptr[i] = 1; }
	bump_reset(&b);
	printf(", bump %4.1f ns/pair", (now() - t0) / N * 1e9);
	struct pool p; pool_init(&p, 32, N);
	t0 = now();
	for (int i = 0; i < N; i++) { ptr[i] = pool_alloc(&p); *(char *)ptr[i] = 1; }
	for (int i = 0; i < N; i++) pool_free(&p, ptr[i]);
	printf(", pool %4.1f ns/pair\n", (now() - t0) / N * 1e9);

	/* 2: churn: keep 100,000 objects live, replace a random one 10 million times */
	srand(1);
	unsigned *victim = malloc(N * sizeof *victim);
	for (int i = 0; i < N; i++) victim[i] = rand() % LIVE;
	for (int i = 0; i < LIVE; i++) ptr[i] = malloc(32);
	t0 = now();
	for (int i = 0; i < N; i++) { free(ptr[victim[i]]); ptr[victim[i]] = malloc(32); }
	printf("10M random replacements: malloc %5.1f ns/pair", (now() - t0) / N * 1e9);
	for (int i = 0; i < LIVE; i++) free(ptr[i]);
	for (int i = 0; i < LIVE; i++) ptr[i] = pool_alloc(&p);
	t0 = now();
	for (int i = 0; i < N; i++) { pool_free(&p, ptr[victim[i]]); ptr[victim[i]] = pool_alloc(&p); }
	printf(", pool %4.1f ns/pair\n", (now() - t0) / N * 1e9);
	return 0;
}
