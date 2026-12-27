/* util.c - two real bugs */
#include <stdlib.h>
#include <string.h>
char *dup_upper(const char *s)
{
    char *r = malloc(strlen(s));            /* bug 1: no room for the NUL */
    strcpy(r, s);
    for (char *p = r; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
    return r;
}
int sum_first(const int *a, int n)
{
    int total;                              /* bug 2: never initialized */
    for (int i = 0; i < n; i++) total += a[i];
    return total;
}
