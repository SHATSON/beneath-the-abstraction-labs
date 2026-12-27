/* heap.c: allocate and free in patterns that fill each of glibc's bins, then stop for gdb */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static void chunk(const char *name, void *p)    /* the 8-byte size field sits just before p */
{
	uint64_t size = ((uint64_t *)p)[-1];
	printf("%-10s user %p  chunk %p  size field %#6lx = %5lu bytes, flags %s%s%s\n", name, p,
	       (char *)p - 16, (unsigned long)size, (unsigned long)(size & ~7UL),
	       size & 1 ? "P" : "-", size & 2 ? "M" : "-", size & 4 ? "A" : "-");
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	char *a = malloc(1), *b = malloc(24), *c = malloc(25), *d = malloc(100);
	chunk("malloc(1)", a); chunk("malloc(24)", b); chunk("malloc(25)", c); chunk("malloc(100)", d);
	char *big = malloc(200000);
	chunk("malloc(200000)", big);

	void *t[10];                       /* 10 frees of one size: 7 go to tcache, 3 to the fastbin */
	for (int i = 0; i < 10; i++) t[i] = malloc(40);
	char *guard1 = malloc(16);
	void *s[9];                        /* 9 frees of 300 bytes: 7 tcache, then the unsorted bin */
	void *sep[9];
	for (int i = 0; i < 9; i++) { s[i] = malloc(300); sep[i] = malloc(16); }  /* separators stop coalescing */
	char *l = malloc(2000); char *guard2 = malloc(16);
	printf("t[0..9] %p .. %p, s[0..8] %p .. %p, l %p\n", t[0], t[9], s[0], s[8], (void *)l);
	for (int i = 0; i < 10; i++) free(t[i]);
	for (int i = 0; i < 9; i++) free(s[i]);
	free(l);
	(void)guard1; (void)guard2; (void)big; (void)sep;
	__builtin_trap();                  /* stop here for gdb (SIGILL outside gdb) */
	return 0;
}
