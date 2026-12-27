/* int80cost.c: the cost of one system call through each entry: syscall versus int 0x80 */
#include <stdio.h>
#include <time.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(void)
{
	int N = 200000; long r; double t0;
	t0 = now(); for (int i = 0; i < N; i++) __asm__ volatile ("syscall" : "=a"(r) : "a"(110L) : "rcx", "r11", "memory");   /* getppid */
	printf("syscall  getppid: %6.0f ns\n", (now() - t0) / N * 1e9);
	t0 = now(); for (int i = 0; i < N; i++) __asm__ volatile ("int $0x80" : "=a"(r) : "a"(64L) : "memory");               /* i386 getppid */
	printf("int 0x80 getppid: %6.0f ns\n", (now() - t0) / N * 1e9);
	return 0;
}
