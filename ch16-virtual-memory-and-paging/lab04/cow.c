/* cow.c: watch copy-on-write after fork through faults, RSS, PSS and physical frames */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define SIZE (64UL << 20)                 /* 64 MiB = 16384 pages */

static long minflt(void) { struct rusage u; getrusage(RUSAGE_SELF, &u); return u.ru_minflt; }
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

static uint64_t pfn(void *addr)            /* needs root, see Lab 2 */
{
	uint64_t e; int fd = open("/proc/self/pagemap", O_RDONLY);
	if (pread(fd, &e, 8, (uintptr_t)addr / 4096 * 8) != 8) e = 0;
	close(fd);
	return e & ((1ULL << 55) - 1);
}

static void mem(const char *who)           /* Rss, Pss, shared and private from smaps_rollup */
{
	char line[256]; long rss = 0, pss = 0, sh = 0, pr = 0, v;
	FILE *f = fopen("/proc/self/smaps_rollup", "r");
	while (fgets(line, sizeof line, f)) {
		if (sscanf(line, "Rss: %ld", &v) == 1) rss = v;
		if (sscanf(line, "Pss: %ld", &v) == 1) pss = v;
		if (sscanf(line, "Shared_Dirty: %ld", &v) == 1) sh += v;
		if (sscanf(line, "Shared_Clean: %ld", &v) == 1) sh += v;
		if (sscanf(line, "Private_Dirty: %ld", &v) == 1) pr += v;
		if (sscanf(line, "Private_Clean: %ld", &v) == 1) pr += v;
	}
	fclose(f);
	printf("  %-30s RSS %6ld KiB  PSS %6ld KiB  shared %6ld KiB  private %6ld KiB\n", who, rss, pss, sh, pr);
}

int main(void)
{
	char *p = mmap(NULL, SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	memset(p, 'P', SIZE);
	printf("parent before fork: page 0 at pfn %#llx\n", (unsigned long long)pfn(p));
	mem("parent before fork");
	fflush(stdout);

	int go[2]; if (pipe(go)) return 1;
	double t0 = now();
	pid_t pid = fork();
	if (pid == 0) {
		printf("fork took %.2f ms\n", (now() - t0) * 1e3);
		printf("child after fork:   page 0 at pfn %#llx\n", (unsigned long long)pfn(p));
		mem("child, nothing written");
		long f0 = minflt(); double t1 = now();
		for (size_t i = 0; i < SIZE / 2; i += 4096) p[i] = 'C';   /* write half the pages */
		printf("child wrote 1 byte in each of %lu pages: %ld faults, %.1f ms\n",
		       SIZE / 2 / 4096, minflt() - f0, (now() - t1) * 1e3);
		printf("child after write:  page 0 at pfn %#llx\n", (unsigned long long)pfn(p));
		mem("child after writing half");
		f0 = minflt();
		for (size_t i = 0; i < SIZE / 2; i += 4096) p[i] = 'D';   /* the same half again */
		printf("child wrote the same pages again: %ld faults\n", minflt() - f0);
		fflush(stdout);
		if (write(go[1], "x", 1) != 1) _exit(1);   /* let the parent look while we still exist */
		sleep(1);
		_exit(0);
	}
	char c; if (read(go[0], &c, 1) != 1) return 1;
	printf("parent sees page 0 = '%c' at pfn %#llx\n", p[0], (unsigned long long)pfn(p));
	mem("parent while child alive");
	waitpid(pid, NULL, 0);
	mem("parent after child exit");
	long f0 = minflt(); double t2 = now();
	for (size_t i = 0; i < SIZE; i += 4096) p[i] = 'Q';
	printf("parent wrote every page after the child exited: %ld faults, %.1f ms\n",
	       minflt() - f0, (now() - t2) * 1e3);
	return 0;
}
