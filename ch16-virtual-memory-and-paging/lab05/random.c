/* random.c: one million random 8-byte reads from a warm 1 GiB file, pread versus mmap */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(int argc, char **argv)
{
	int fd = open(argv[1], O_RDONLY); struct stat st; fstat(fd, &st);
	size_t n = 1000000, words = st.st_size / 8; uint64_t *idx = malloc(n * 8), s = 0, v;
	srand(1); for (size_t i = 0; i < n; i++) idx[i] = ((uint64_t)rand() << 31 ^ rand()) % words;
	double t0 = now();
	for (size_t i = 0; i < n; i++) { if (pread(fd, &v, 8, idx[i] * 8) != 8) return 1; s += v; }
	double t1 = now();
	uint64_t *p = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
	madvise(p, st.st_size, MADV_RANDOM);
	double t2 = now();
	for (size_t i = 0; i < n; i++) s -= p[idx[i]];
	double t3 = now();
	for (size_t i = 0; i < n; i++) s += p[idx[i]];
	double t4 = now();
	printf("pread:            %6.0f ns per read\n", (t1 - t0) / n * 1e9);
	printf("mmap, first pass: %6.0f ns per read (includes faults)\n", (t3 - t2) / n * 1e9);
	printf("mmap, second pass:%6.0f ns per read\n", (t4 - t3) / n * 1e9);
	printf("check %llu\n", (unsigned long long)s);  /* should equal the pread-only sum */
	return 0;
}
