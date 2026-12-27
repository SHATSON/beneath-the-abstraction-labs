/* suspicious.c - five bugs that compile cleanly with default flags. Which tools find which? */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Bug A: leaks 'copy' when the name is empty. */
char *dup_name(const char *name)
{
    char *copy = malloc(strlen(name) + 1);
    if (!copy) return NULL;
    if (name[0] == '\0') return NULL;
    strcpy(copy, name);
    return copy;
}

/* Bug B: malloc's result used without a check. */
int *make_counts(size_t n)
{
    int *c = malloc(n * sizeof *c);
    c[0] = 0;
    return c;
}

/* Bug C: 'total' is uninitialized when n == 0... and also added to before being set. */
int sum(const int *v, int n)
{
    int total;
    for (int i = 0; i < n; i++) total += v[i];
    return total;
}

/* Bug D: the file is closed twice on the error path. */
int first_byte(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    int c = fgetc(f);
    if (c == EOF) { fclose(f); }
    fclose(f);
    return c;
}

/* Bug E: format string doesn't match the argument type. */
void report(size_t bytes)
{
    printf("read %d bytes\n", bytes);
}
