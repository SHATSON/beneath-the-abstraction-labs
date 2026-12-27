/* mmapvsread.c: read a file with read(2) at several buffer sizes and with mmap(2) */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static long faults(void) { struct rusage u; getrusage(RUSAGE_SELF, &u); return u.ru_minflt + u.ru_majflt; }

static uint64_t sum(const uint64_t *p, size_t n)   /* touch every byte: the work is the same in every case */
{
	uint64_t s = 0;
	for (size_t i = 0; i < n / 8; i++) s += p[i];
	return s;
}

static void report(const char *how, double t, long f, uint64_t s, size_t size, long calls)
{
	printf("%-26s %7.1f ms  %6.2f GB/s  %7ld syscalls  %7ld faults  (sum %016llx)\n",
	       how, t * 1e3, size / t / 1e9, calls, f, (unsigned long long)s);
}

int main(int argc, char **argv)
{
	int fd = open(argv[1], O_RDONLY);
	struct stat st; fstat(fd, &st);
	size_t size = st.st_size;
	const char *what = argc > 2 ? argv[2] : "all";

	static size_t bufs[] = { 4096, 65536, 1 << 20 };
	for (int b = 0; b < 3 && (!strcmp(what, "all") || !strcmp(what, "read")); b++) {
		uint64_t *buf = aligned_alloc(4096, bufs[b]), s = 0;
		memset(buf, 0, bufs[b]);
		long f0 = faults(), calls = 0; double t0 = now(); ssize_t n;
		lseek(fd, 0, SEEK_SET);
		while ((n = read(fd, buf, bufs[b])) > 0) { s += sum(buf, n); calls++; }
		char name[48]; snprintf(name, sizeof name, "read, %zu KiB buffer", bufs[b] / 1024);
		report(name, now() - t0, faults() - f0, s, size, calls + 1);
		free(buf);
	}
	static const struct { const char *name; int flags; int advice; } m[] = {
		{ "mmap", 0, -1 }, { "mmap + MADV_SEQUENTIAL", 0, MADV_SEQUENTIAL },
		{ "mmap + MAP_POPULATE", MAP_POPULATE, -1 },
	};
	for (int i = 0; i < 3 && (!strcmp(what, "all") || !strcmp(what, "mmap")); i++) {
		long f0 = faults(); double t0 = now();
		uint64_t *p = mmap(NULL, size, PROT_READ, MAP_PRIVATE | m[i].flags, fd, 0);
		if (m[i].advice >= 0) madvise(p, size, m[i].advice);
		uint64_t s = sum(p, size);
		munmap(p, size);
		report(m[i].name, now() - t0, faults() - f0, s, size, m[i].advice >= 0 ? 3 : 2);
	}
	return 0;
}
