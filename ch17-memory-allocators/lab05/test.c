/* test.c: random workload against fl.h, checking every invariant; then fragmentation */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <time.h>
#include "fl.h"
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

#define SLOTS 20000
static struct { unsigned char *p; size_t n; } live[SLOTS];

static void check(struct fl *h)            /* walk every block: tags agree, no two free neighbours */
{
	size_t nfree = 0, inlist = 0; int prev_free = 0;
	for (char *b = h->start; b < h->brk; b += SIZE(b)) {
		if (*HDR(b) != *FTR(b)) { printf("header/footer mismatch at %p\n", (void *)b); exit(1); }
		if (((uintptr_t)b + 8) % 16) { printf("misaligned payload\n"); exit(1); }
		if (!USED(b)) { if (prev_free) { printf("uncoalesced neighbours\n"); exit(1); } nfree++; }
		prev_free = !USED(b);
	}
	for (char *b = h->free; b; b = NEXT_FREE(b)) inlist++;
	if (inlist != nfree) { printf("free list has %zu blocks, heap has %zu\n", inlist, nfree); exit(1); }
}

static size_t pick_size(void)               /* mostly small, some medium, a few large */
{
	int r = rand() % 100;
	if (r < 70) return 1 + rand() % 64;
	if (r < 95) return 64 + rand() % 960;
	return 1024 + rand() % 31744;
}

static void run(int best, int ops, int validate)
{
	struct fl h; fl_init(&h, 1UL << 32, best);
	srand(42); memset(live, 0, sizeof live);
	size_t live_bytes = 0, peak_live = 0;
	double t0 = now();
	for (int i = 0; i < ops; i++) {
		int s = rand() % SLOTS;
		if (live[s].p) {
			for (size_t k = 0; k < live[s].n; k++)        /* was it overwritten by a neighbour? */
				if (live[s].p[k] != (unsigned char)s) { printf("corruption in slot %d\n", s); exit(1); }
			fl_free(&h, live[s].p); live_bytes -= live[s].n; live[s].p = NULL;
		} else {
			size_t n = pick_size();
			live[s].p = fl_malloc(&h, n); live[s].n = n;
			memset(live[s].p, (unsigned char)s, n);
			live_bytes += n; if (live_bytes > peak_live) peak_live = live_bytes;
		}
		if (validate && i % 1000 == 0) check(&h);
	}
	double t = now() - t0;
	check(&h);
	printf("%s fit: %7d ops, %4.0f ns/op, peak live %.2f MB, peak heap %.2f MB, overhead %5.1f%%\n",
	       best ? "best " : "first", ops, t / ops * 1e9, peak_live / 1e6, h.peak / 1e6, 100.0 * (h.peak - peak_live) / peak_live);
}

static void run_glibc(int ops)              /* the same workload through malloc, for comparison */
{
	srand(42); memset(live, 0, sizeof live);
	size_t live_bytes = 0, peak_live = 0, peak_heap = 0;
	double t0 = now(), tm = 0;
	for (int i = 0; i < ops; i++) {
		int s = rand() % SLOTS;
		if (live[s].p) { free(live[s].p); live_bytes -= live[s].n; live[s].p = NULL; }
		else {
			size_t n = pick_size();
			live[s].p = malloc(n); live[s].n = n; memset(live[s].p, (unsigned char)s, n);
			live_bytes += n; if (live_bytes > peak_live) peak_live = live_bytes;
		}
		if (i % 256 == 0) {                     /* sample the heap size (not timed) */
			double t1 = now(); struct mallinfo2 m = mallinfo2();
			if (m.arena + m.hblkhd > peak_heap) peak_heap = m.arena + m.hblkhd;
			tm += now() - t1;
		}
	}
	double t = now() - t0 - tm;
	printf("glibc    : %7d ops, %4.0f ns/op, peak live %.2f MB, peak heap %.2f MB, overhead %5.1f%%\n",
	       ops, t / ops * 1e9, peak_live / 1e6, peak_heap / 1e6, 100.0 * (peak_heap - peak_live) / peak_live);
	for (int s = 0; s < SLOTS; s++) free(live[s].p);
}

int main(void)
{
	run(0, 200000, 1);
	run(1, 200000, 1);
	run(0, 2000000, 0);
	run(1, 2000000, 0);
	run_glibc(2000000);
	return 0;
}
