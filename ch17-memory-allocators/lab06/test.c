/* test.c: buddy allocator: correctness, then internal fragmentation for several size mixes */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "buddy.h"

#define SLOTS 20000
static struct { unsigned char *p; size_t n; } live[SLOTS];
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

static size_t mixed(void) { int r = rand() % 100; return r < 70 ? 1 + rand() % 64 : r < 95 ? 64 + rand() % 960 : 1024 + rand() % 31744; }
static size_t pow2(void)  { return 1UL << (5 + rand() % 8); }             /* exactly 32 .. 4096 */
static size_t pow2p1(void) { return (1UL << (5 + rand() % 8)) + 1; }      /* one byte more */

static void run(const char *name, size_t (*pick)(void), int ops)
{
	struct buddy b; buddy_init(&b); srand(42); memset(live, 0, sizeof live);
	double worst = 0, sum = 0; long samples = 0; double t0 = now();
	for (int i = 0; i < ops; i++) {
		int s = rand() % SLOTS;
		if (live[s].p) {
			for (size_t k = 0; k < live[s].n; k++)
				if (live[s].p[k] != (unsigned char)s) { printf("corruption\n"); exit(1); }
			buddy_free(&b, live[s].p, live[s].n); live[s].p = NULL;
		} else {
			size_t n = pick(); live[s].p = buddy_alloc(&b, n); live[s].n = n;
			memset(live[s].p, (unsigned char)s, n);
		}
		if (i > ops / 10) {               /* after warm-up: wasted fraction of allocated bytes */
			double w = 1.0 - (double)b.requested / b.allocated;
			sum += w; samples++; if (w > worst) worst = w;
		}
	}
	double t = now() - t0;
	for (int s = 0; s < SLOTS; s++) if (live[s].p) buddy_free(&b, live[s].p, live[s].n);
	int whole = b.free[MAX_ORDER] != NULL;    /* everything merged back into one block? */
	printf("%-22s internal fragmentation: average %4.1f%%, worst %4.1f%%; %3.0f ns/op; all merged back: %s\n",
	       name, 100 * sum / samples, 100 * worst, t / ops * 1e9, whole ? "yes" : "NO");
}

int main(void)
{
	run("mixed sizes", mixed, 2000000);
	run("powers of two", pow2, 2000000);
	run("powers of two plus 1", pow2p1, 2000000);
	return 0;
}
