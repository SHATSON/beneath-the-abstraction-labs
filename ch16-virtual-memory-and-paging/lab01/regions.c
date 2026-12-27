/* regions.c: put something in every kind of region, then print our own map */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <pthread.h>
#include <unistd.h>
#include <fcntl.h>

int initialised = 42;                 /* .data */
int zeroed;                           /* .bss  */
const char banner[] = "read-only";    /* .rodata */
static __thread int per_thread = 7;   /* TLS block of the main thread */

static void *thread_fn(void *a) { pause(); return a; }

int main(void)
{
	int on_stack = 1;
	char *small = malloc(64);                       /* brk heap */
	char *big = malloc(1 << 20);                    /* above the mmap threshold: its own mapping */
	char *anon = mmap(NULL, 3 * 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	int fd = open("/etc/services", O_RDONLY);
	char *file = mmap(NULL, 4096, PROT_READ, MAP_PRIVATE, fd, 0);
	pthread_t t; pthread_create(&t, NULL, thread_fn, NULL);
	memset(anon, 1, 4096);

	printf("main       %p   (text)\n", (void *)main);
	printf("banner     %p   (rodata)\n", (void *)banner);
	printf("initialised%p   (data)\n", (void *)&initialised);
	printf("zeroed     %p   (bss)\n", (void *)&zeroed);
	printf("small      %p   (malloc 64)\n", (void *)small);
	printf("big        %p   (malloc 1 MiB)\n", (void *)big);
	printf("anon       %p   (mmap anonymous)\n", (void *)anon);
	printf("file       %p   (mmap /etc/services)\n", (void *)file);
	printf("per_thread %p   (TLS)\n", (void *)&per_thread);
	printf("printf     %p   (libc)\n", (void *)printf);
	printf("on_stack   %p   (stack)\n\n", (void *)&on_stack);
	fflush(stdout);

	char cmd[64]; snprintf(cmd, sizeof cmd, "cat /proc/%d/maps", getpid());
	system(cmd);
	return 0;
}
