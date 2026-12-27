/* compat.c: the 32-bit system call interface, still present inside a 64-bit process.
 * gcc -O2 -no-pie -o compat compat.c   (non-PIE: static data below 4 GiB) */
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

static long int80(long nr, long a, long b, long c)   /* i386 convention: eax; ebx, ecx, edx */
{
	long ret;
	__asm__ volatile ("int $0x80" : "=a"(ret) : "a"(nr), "b"(a), "c"(b), "d"(c) : "memory");
	return ret;
}
static long sysc(long nr, long a, long b, long c)    /* x86-64 convention: rax; rdi, rsi, rdx */
{
	long ret;
	__asm__ volatile ("syscall" : "=a"(ret) : "a"(nr), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
	return ret;
}

static char lowbuf[] = "written through int 0x80 from a buffer below 4 GiB\n";
static char dirname_[] = "made-by-accident";

int main(void)
{
	char stackbuf[] = "written through int 0x80 from the stack\n";
	printf("getpid(): syscall #39 = %ld, int 0x80 #20 = %ld\n", sysc(39, 0, 0, 0), int80(20, 0, 0, 0));
	printf("int 0x80 #4 (write), static buffer at %p: returned %ld\n", (void *)lowbuf, int80(4, 1, (long)lowbuf, strlen(lowbuf)));
	printf("int 0x80 #4 (write), stack buffer at %p: returned %ld\n", (void *)stackbuf, int80(4, 1, (long)stackbuf, strlen(stackbuf)));
	/* the same number means different calls: 39 is getpid for syscall, mkdir for int 0x80 */
	long r = int80(39, (long)dirname_, 0755, 0);
	struct stat st;
	printf("int 0x80 #39 returned %ld; directory \"%s\" %s\n", r, dirname_, stat(dirname_, &st) == 0 ? "now exists" : "does not exist");
	rmdir(dirname_);

	/* the vsyscall page: a fixed address from 2002, now emulated by a trap into the kernel */
	typedef long (*gtod_t)(struct timeval *, void *);
	gtod_t vgtod = (gtod_t)0xffffffffff600000UL;
	struct timeval tv; struct timespec a, b; int N = 200000;
	clock_gettime(CLOCK_MONOTONIC, &a); for (int i = 0; i < N; i++) vgtod(&tv, NULL); clock_gettime(CLOCK_MONOTONIC, &b);
	printf("vsyscall gettimeofday: %.0f ns per call (tv_sec %ld)\n", ((b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec)) / N, (long)tv.tv_sec);
	clock_gettime(CLOCK_MONOTONIC, &a); for (int i = 0; i < N; i++) gettimeofday(&tv, NULL); clock_gettime(CLOCK_MONOTONIC, &b);
	printf("vDSO gettimeofday:     %.0f ns per call\n", ((b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec)) / N);
	clock_gettime(CLOCK_MONOTONIC, &a); for (int i = 0; i < N; i++) int80(78, (long)&tv, 0, 0); clock_gettime(CLOCK_MONOTONIC, &b);
	printf("int 0x80 gettimeofday: %.0f ns per call\n", ((b.tv_sec - a.tv_sec) * 1e9 + (b.tv_nsec - a.tv_nsec)) / N);
	return 0;
}
