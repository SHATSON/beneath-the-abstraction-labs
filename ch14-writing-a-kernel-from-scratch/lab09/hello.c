/* hello.c - the first C program for our kernel */
#include "lib/ulib.h"

int main(int argc, char **argv)
{
    printf("hello from %s, pid %d, %d argument(s):", argv[0], getpid(), argc);
    for (int i = 1; i < argc; i++) printf(" [%s]", argv[i]);
    printf("\n");
    char *p = malloc(100000);                 /* exercises sbrk */
    memset(p, 'x', 100000);
    printf("malloc(100000) = %lx, filled\n", (uint64_t)p);
    return 42;
}
