/* test.c: a cache of 200-byte "inode" objects: speed, memory, and slab fragmentation */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "slab.h"

struct inode { void *link; long ino; int refcount; char lock[64]; char data[112]; };  /* 200 bytes */
static void inode_ctor(void *p) { struct inode *i = p; memset(i->lock, 0, sizeof i->lock); i->refcount = 0; }

#define N 1000000
static struct inode *obj[N];
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

int main(void)
{
	struct cache c; cache_init(&c, sizeof(struct inode), inode_ctor);
	printf("object %zu bytes -> slot %zu bytes, %u per 64 KiB slab, %.1f%% of each slab unused\n",
	       sizeof(struct inode), c.size, c.per_slab, 100.0 * (SLAB_SIZE - c.per_slab * c.size) / SLAB_SIZE);

	double t0 = now();
	for (int i = 0; i < N; i++) { obj[i] = cache_alloc(&c); obj[i]->ino = i; obj[i]->refcount++; }
	double t1 = now();
	printf("1M allocations: %.1f ns each, %zu slabs = %.1f MB for %.1f MB of objects\n",
	       (t1 - t0) / N * 1e9, c.slabs, c.slabs * SLAB_SIZE / 1e6, N * sizeof(struct inode) / 1e6);

	srand(1);                                    /* free 90% of them, at random */
	for (int i = 0; i < N; i++) if (rand() % 10) { obj[i]->refcount--; cache_free(&c, obj[i]); obj[i] = NULL; }
	printf("after freeing 90%% at random: %zu slabs = %.1f MB still held for %.1f MB of live objects\n",
	       c.slabs, c.slabs * SLAB_SIZE / 1e6, N / 10 * sizeof(struct inode) / 1e6);
	for (int i = 0; i < N; i++) if (obj[i]) { obj[i]->refcount--; cache_free(&c, obj[i]); obj[i] = NULL; }

	for (int i = 0; i < N; i++) obj[i] = cache_alloc(&c);
	for (int i = 0; i < N * 9 / 10; i++) { cache_free(&c, obj[i]); obj[i] = NULL; }   /* free the oldest 90% */
	printf("after freeing the oldest 90%%: %zu slabs = %.1f MB\n", c.slabs, c.slabs * SLAB_SIZE / 1e6);
	for (int i = 0; i < N; i++) if (obj[i]) cache_free(&c, obj[i]);

	/* churn: 100,000 live, replace a random one 10 million times; slab vs malloc */
	for (int i = 0; i < 100000; i++) obj[i] = cache_alloc(&c);
	unsigned *v = malloc(10000000 * sizeof *v); for (int i = 0; i < 10000000; i++) v[i] = rand() % 100000;
	t0 = now();
	for (int i = 0; i < 10000000; i++) { cache_free(&c, obj[v[i]]); obj[v[i]] = cache_alloc(&c); }
	t1 = now();
	c.use_magazine = 1;
	double tm0 = now();
	for (int i = 0; i < 10000000; i++) { cache_free(&c, obj[v[i]]); obj[v[i]] = cache_alloc(&c); }
	double tm1 = now();
	c.use_magazine = 0;
	while (c.nmag) cache_free(&c, c.mag[--c.nmag]);
	for (int i = 0; i < 100000; i++) cache_free(&c, obj[i]);
	for (int i = 0; i < 100000; i++) { obj[i] = malloc(sizeof(struct inode)); inode_ctor(obj[i]); }
	double t2 = now();
	for (int i = 0; i < 10000000; i++) { free(obj[v[i]]); obj[v[i]] = malloc(sizeof(struct inode)); inode_ctor(obj[v[i]]); }
	double t3 = now();
	printf("10M replacements: slab %.1f ns, slab + magazine %.1f ns, malloc + constructor %.1f ns each\n",
	       (t1 - t0) / 1e7 * 1e9, (tm1 - tm0) / 1e7 * 1e9, (t3 - t2) / 1e7 * 1e9);
	return 0;
}
