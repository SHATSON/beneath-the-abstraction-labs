/* touch.c: what does a minor fault cost? touch 256 MiB of fresh memory three ways */
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/resource.h>
#include <time.h>

#define SIZE (256UL << 20)
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static long minflt(void) { struct rusage u; getrusage(RUSAGE_SELF, &u); return u.ru_minflt; }

static void run(const char *name, int flags, int second_pass)
{
	long f0 = minflt(); double t0 = now();
	char *p = mmap(NULL, SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | flags, -1, 0);
	double t1 = now();
	for (size_t i = 0; i < SIZE; i += 4096) p[i] = 1;
	double t2 = now();
	if (second_pass) { for (size_t i = 0; i < SIZE; i += 4096) p[i] = 2; }
	double t3 = now();
	printf("%-20s mmap %5.1f ms, first touch %6.1f ms, %6ld faults, %5.0f ns per 4 KiB page\n",
	       name, (t1 - t0) * 1e3, (t2 - t1) * 1e3, minflt() - f0, ((t2 - t0) * 1e9) / (SIZE / 4096));
	if (second_pass) printf("%-20s second touch %6.1f ms\n", "", (t3 - t2) * 1e3);
	munmap(p, SIZE);
}

int main(void)
{
	run("demand paging", 0, 1);
	run("MAP_POPULATE", MAP_POPULATE, 0);
	run("demand paging again", 0, 0);
	return 0;
}
