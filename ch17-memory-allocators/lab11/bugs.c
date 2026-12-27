/* bugs.c: three classic heap bugs. usage: bugs overflow [SIZE] | uaf | double */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (!strcmp(argv[1], "overflow")) {          /* write 1 byte past a SIZE-byte block */
		size_t n = argc > 2 ? atoi(argv[2]) : 24;
		char *a = malloc(n), *b = malloc(24);
		strcpy(b, "precious");
		memset(a, 'A', n + 1);
		printf("b = \"%s\"\n", b);
		free(a); free(b);
		puts("overflow: freed without complaint");
	} else if (!strcmp(argv[1], "uaf")) {        /* use after free: write through a dangling pointer */
		char *a = malloc(64);
		free(a);
		strcpy(a, "dangling write");
		char *b = malloc(64);                    /* likely the same memory, reused */
		printf("new block %s the old one; it contains \"%.14s\"\n", a == b ? "reuses" : "differs from", b);
		for (int i = 0; i < 5000; i++) free(malloc(64));   /* cycle the quarantine */
		puts("uaf: survived");
	} else {                                     /* double free */
		char *a = malloc(64);
		free(a); free(a);
		char *b = malloc(64), *c = malloc(64);
		printf("double free: two later mallocs returned %s\n", b == c ? "THE SAME BLOCK" : "different blocks");
	}
	return 0;
}
