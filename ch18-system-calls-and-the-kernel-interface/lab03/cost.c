/* cost.c: what does crossing into the kernel cost? */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#define N 2000000
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
__attribute__((noinline)) static long nothing(long x) { __asm__ volatile ("" : "+r"(x)); return x; }

#define BENCH(name, expr) do { \
	double best = 1e9; \
	for (int rep = 0; rep < 5; rep++) { \
		double t0 = now(); for (int i = 0; i < N; i++) { expr; } double t = (now() - t0) / N * 1e9; \
		if (t < best) best = t; } \
	printf("%-44s %7.1f ns\n", name, best); } while (0)

int main(void)
{
	int zero = open("/dev/zero", O_RDONLY), null = open("/dev/null", O_WRONLY);
	char c; struct timespec ts; struct timeval tv;
	BENCH("function call (baseline)", nothing(i));
	BENCH("getppid() via glibc", getppid());
	BENCH("syscall(SYS_getppid) via glibc syscall()", syscall(SYS_getppid));
	BENCH("syscall 999 (no such call: ENOSYS)", syscall(999));
	BENCH("close(-1) (EBADF)", close(-1));
	BENCH("read(/dev/zero, 1 byte)", (void)!read(zero, &c, 1));
	BENCH("write(/dev/null, 1 byte)", (void)!write(null, &c, 1));
	BENCH("clock_gettime(MONOTONIC) via vDSO", clock_gettime(CLOCK_MONOTONIC, &ts));
	BENCH("clock_gettime(MONOTONIC) as a real syscall", syscall(SYS_clock_gettime, CLOCK_MONOTONIC, &ts));
	BENCH("gettimeofday() via vDSO", gettimeofday(&tv, NULL));
	BENCH("time(NULL) via vDSO", (void)time(NULL));
	BENCH("clock_gettime(PROCESS_CPUTIME) (no vDSO)", clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts));
	return 0;
}
