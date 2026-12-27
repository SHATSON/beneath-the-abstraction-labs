/* target.c: put a recognisable string in a fresh page, say where it is, then wait */
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
int main(void)
{
	char *p = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	strcpy(p + 0x123, "Hello from user space, found by walking the page tables");
	printf("pid %d: string at %p\n", getpid(), (void *)(p + 0x123));
	fflush(stdout);
	sleep(600);
	return 0;
}
