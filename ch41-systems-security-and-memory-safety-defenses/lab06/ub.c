/* ub.c - undefined behaviour that is not a memory access bug, for UBSan and MSan (Lab 6). */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

__attribute__((noinline)) int will_wrap(int x) { return x + 1 > x; }   /* "can x + 1 overflow?" */
__attribute__((noinline)) int scale(int x, int sh) { return x << sh; }
__attribute__((noinline)) int pick(const int *t, int i) { return t[i]; }
__attribute__((noinline)) int sum_uninit(int n) { int a[8]; int s = 0;
    for (int i = 0; i < n; i++) a[i] = i;                               /* fills only n of 8 */
    for (int i = 0; i < 8; i++) s += a[i];
    return s; }

int main(int argc, char **argv) {
    const char *c = argc > 1 ? argv[1] : "";
    int table[4] = {10, 20, 30, 40};
    if (!strcmp(c, "overflow")) printf("will_wrap(INT_MAX) = %d\n", will_wrap(INT_MAX));
    if (!strcmp(c, "shift"))    printf("scale(1, 33) = %d\n", scale(1, atoi("33")));
    if (!strcmp(c, "index"))    printf("pick(table, 4) = %d\n", pick(table, atoi("4")));
    if (!strcmp(c, "uninit"))   printf("sum_uninit(5) = %d\n", sum_uninit(atoi("5")));
    return 0;
}
