/* bugs.c - six classic memory bugs, one per command-line argument. Each "works" when run
 * normally (or appears to), which is exactly what makes them dangerous. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int heap_overflow(void)
{
    char *buf = malloc(8);
    strcpy(buf, "12345678");            /* 9 bytes including the terminator */
    int r = buf[0];
    free(buf);
    return r;
}

static int use_after_free(void)
{
    int *p = malloc(sizeof *p);
    *p = 42;
    free(p);
    return *p;                          /* reads freed memory */
}

static int double_free(void)
{
    char *p = malloc(16);
    free(p);
    free(p);
    return 0;
}

static int leak(void)
{
    for (int i = 0; i < 10; i++) {
        char *p = malloc(100);
        p[0] = 'x';                     /* never freed */
    }
    return 0;
}

static int stack_overflow(void)
{
    int a[4] = { 1, 2, 3, 4 };
    volatile int i = 4;                 /* volatile: hide the bug from the compiler */
    return a[i];
}

static int uninitialized(void)
{
    int *p = malloc(4 * sizeof *p);
    int r = p[2] > 0 ? 1 : 0;           /* branch on a value never written */
    free(p);
    return r;
}

int main(int argc, char **argv)
{
    const char *which = argc > 1 ? argv[1] : "";
    struct { const char *name; int (*fn)(void); } t[] = {
        { "heap", heap_overflow }, { "uaf", use_after_free }, { "double", double_free },
        { "leak", leak }, { "stack", stack_overflow }, { "uninit", uninitialized } };
    for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++)
        if (!strcmp(which, t[i].name)) {
            printf("%s: returned %d\n", which, t[i].fn());
            return 0;
        }
    fprintf(stderr, "usage: %s heap|uaf|double|leak|stack|uninit\n", argv[0]);
    return 2;
}
