/* madv.c: what madvise() and mlock() actually do to a mapping */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

#define SIZE (64UL << 20)
static char *p;

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static long majflt(void) { struct rusage u; getrusage(RUSAGE_SELF, &u); return u.ru_majflt; }
static long minflt(void) { struct rusage u; getrusage(RUSAGE_SELF, &u); return u.ru_minflt; }

/* Print the smaps fields of the mapping that contains p */
static void show(const char *when)
{
	char line[256], *want[] = { "Rss:", "LazyFree:", "Swap:", "Locked:" };
	long val[4] = { 0 };
	FILE *f = fopen("/proc/self/smaps", "r");
	int inside = 0;
	while (fgets(line, sizeof line, f)) {
		unsigned long a, b;
		if (sscanf(line, "%lx-%lx ", &a, &b) == 2 && strchr(line, '-') < strchr(line, ' ')) {
			inside = (uintptr_t)p >= a && (uintptr_t)p < b;
			continue;
		}
		for (int i = 0; inside && i < 4; i++)
			if (!strncmp(line, want[i], strlen(want[i]))) val[i] = atol(line + strlen(want[i]));
	}
	fclose(f);
	printf("  %-34s Rss %6ld KiB  LazyFree %6ld KiB  Swap %6ld KiB  Locked %6ld KiB\n",
	       when, val[0], val[1], val[2], val[3]);
}

static void fill(char c) { memset(p, c, SIZE); }

int main(void)
{
	p = mmap(NULL, SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

	puts("MADV_DONTNEED: drop the pages now; the next access sees zeros");
	fill('A'); show("after writing 64 MiB");
	madvise(p, SIZE, MADV_DONTNEED); show("after MADV_DONTNEED");
	printf("  p[0] is now %d\n", p[0]);

	puts("MADV_FREE: the kernel may drop the pages later, if it needs memory");
	fill('B'); madvise(p, SIZE, MADV_FREE); show("after MADV_FREE");
	printf("  p[0] is still '%c'\n", p[0]);
	p[0] = 'b'; show("after writing one byte again");

	puts("MADV_PAGEOUT: reclaim now (anonymous pages go to swap)");
	fill('C'); show("after writing 64 MiB");
	double t0 = now(); madvise(p, SIZE, MADV_PAGEOUT);
	printf("  MADV_PAGEOUT took %.1f ms\n", (now() - t0) * 1e3);
	show("after MADV_PAGEOUT");
	long maj = majflt(), min = minflt(); t0 = now();
	for (size_t i = 0; i < SIZE; i += 4096) if (p[i] != 'C') { puts("  corrupt!"); return 1; }
	printf("  reading it all back: %ld major + %ld minor faults, %.1f ms\n",
	       majflt() - maj, minflt() - min, (now() - t0) * 1e3);
	show("after reading back");

	puts("mlock: pages stay resident, MADV_PAGEOUT is ignored");
	if (mlock(p, SIZE)) { perror("  mlock"); return 1; }
	show("after mlock");
	madvise(p, SIZE, MADV_PAGEOUT); show("after MADV_PAGEOUT on locked pages");
	munlock(p, SIZE); madvise(p, SIZE, MADV_PAGEOUT); show("after munlock + MADV_PAGEOUT");
	maj = majflt(); min = minflt(); t0 = now();
	for (size_t i = 0; i < SIZE; i += 4096) if (p[i] != 'C') { puts("  corrupt!"); return 1; }
	printf("  reading it all back from swap: %ld major + %ld minor faults, %.1f ms\n",
	       majflt() - maj, minflt() - min, (now() - t0) * 1e3);
	show("after reading back");
	return 0;
}
