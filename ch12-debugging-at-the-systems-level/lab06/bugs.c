/* bugs.c - five classic memory bugs, one per command-line argument. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

__attribute__((noinline)) static int heap_overflow(void)
{
    int *a = malloc(10 * sizeof *a);
    for (int i = 0; i <= 10; i++) a[i] = i;          /* writes a[10] */
    int r = a[3];
    free(a);
    return r;
}

__attribute__((noinline)) static int use_after_free(void)
{
    char *s = malloc(32);
    strcpy(s, "hello");
    free(s);
    return s[0];                                      /* reads freed memory */
}

__attribute__((noinline)) static int leak(void)
{
    for (int i = 0; i < 100; i++) {
        char *p = malloc(100);
        p[0] = 1;                                     /* never freed */
    }
    return 0;
}

__attribute__((noinline)) static int uninitialized(int n)
{
    int *v = malloc(n * sizeof *v);                   /* contents are garbage */
    int sum = 0;
    for (int i = 0; i < n; i++) sum += v[i];
    int r = sum > 100 ? 1 : 0;                        /* a decision based on garbage */
    free(v);
    return r;
}

__attribute__((noinline)) static int stack_overflow(int i)
{
    int buf[8] = {0};
    buf[i] = 42;                                      /* i == 8: one past the end */
    return buf[0];
}

int main(int argc, char **argv)
{
    const char *which = argc > 1 ? argv[1] : "";
    int r = 0;
    if (!strcmp(which, "heap"))   r = heap_overflow();
    if (!strcmp(which, "uaf"))    r = use_after_free();
    if (!strcmp(which, "leak"))   r = leak();
    if (!strcmp(which, "uninit")) r = uninitialized(16);
    if (!strcmp(which, "stack"))  r = stack_overflow(argc + 6);   /* 8, unknown at compile time */
    printf("%s: returned %d\n", which, r);
    return 0;
}
