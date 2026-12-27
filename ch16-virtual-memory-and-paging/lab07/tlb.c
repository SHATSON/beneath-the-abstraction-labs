/* tlb.c: chase pointers through 1 GiB with 4 KiB, transparent 2 MiB, hugetlbfs 2 MiB and 1 GiB pages
 *
 * Every hop goes to a random cache line in a random page, so almost every hop
 * misses the cache, and with small pages it misses the TLB too.
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <linux/mman.h>

static size_t SIZE = 1UL << 30;
#define LINE 64
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

static long smaps_kb(void *p, const char *field)
{
	char line[256]; long v = 0; int in = 0; unsigned long a, b;
	FILE *f = fopen("/proc/self/smaps", "r");
	while (fgets(line, sizeof line, f)) {
		if (sscanf(line, "%lx-%lx ", &a, &b) == 2 && strchr(line, '-') < strchr(line, ' ')) {
			in = (uintptr_t)p >= a && (uintptr_t)p < b; continue;
		}
		if (in && !strncmp(line, field, strlen(field))) { v = atol(line + strlen(field)); break; }
	}
	fclose(f);
	return v;
}

static void chase(const char *name, int mflags, int advice)
{
	char *mem = mmap(NULL, SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | mflags, -1, 0);
	if (mem == MAP_FAILED) { printf("%-28s mmap failed\n", name); return; }
	if (advice >= 0) madvise(mem, SIZE, advice);
	size_t n = SIZE / LINE;                  /* one slot per cache line */
	uint32_t *order = malloc(n * sizeof *order);
	for (size_t i = 0; i < n; i++) order[i] = i;
	srand(42);
	for (size_t i = n - 1; i > 0; i--) {     /* random cycle through every line */
		size_t j = ((size_t)rand() << 16 ^ rand()) % (i + 1);
		uint32_t t = order[i]; order[i] = order[j]; order[j] = t;
	}
	double t0 = now();
	for (size_t i = 0; i < n; i++)
		*(void **)(mem + (size_t)order[i] * LINE) = mem + (size_t)order[(i + 1) % n] * LINE;
	double setup = now() - t0;
	free(order);
	long steps = 20000000; void **q = (void **)mem;
	t0 = now();
	for (long i = 0; i < steps; i++) q = *q;
	double t = now() - t0;
	printf("%-28s %6.1f ns per hop   (setup %5.2f s, KernelPageSize %7ld kB, AnonHugePages %7ld kB) %p\n",
	       name, t / steps * 1e9, setup, smaps_kb(mem, "KernelPageSize:"), smaps_kb(mem, "AnonHugePages:"), (void *)q);
	munmap(mem, SIZE);
}

int main(int argc, char **argv)
{
	if (argc > 1) {                          /* sweep: tlb SIZE_MIB... with 4 KiB and THP */
		for (int i = 1; i < argc; i++) {
			SIZE = strtoul(argv[i], NULL, 0) << 20;
			char a[64], b[64];
			snprintf(a, sizeof a, "%5s MiB, 4 KiB pages", argv[i]);
			snprintf(b, sizeof b, "%5s MiB, THP", argv[i]);
			chase(a, 0, MADV_NOHUGEPAGE);
			chase(b, 0, MADV_HUGEPAGE);
		}
		return 0;
	}
	chase("4 KiB pages (THP off)", 0, MADV_NOHUGEPAGE);
	chase("THP via MADV_HUGEPAGE", 0, MADV_HUGEPAGE);
	chase("hugetlbfs 2 MiB pages", MAP_HUGETLB | MAP_HUGE_2MB, -1);
	chase("hugetlbfs 1 GiB page", MAP_HUGETLB | MAP_HUGE_1GB, -1);
	return 0;
}
