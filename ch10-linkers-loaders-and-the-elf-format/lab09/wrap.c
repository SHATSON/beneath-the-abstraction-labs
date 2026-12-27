/* wrap.c - link-time interposition with ld --wrap: works for static binaries too. */
#include <stdio.h>
#include <stdlib.h>
void *__real_malloc(size_t n);                 /* ld resolves this to the real malloc */
static unsigned long calls;
void *__wrap_malloc(size_t n)                  /* ld redirects every call to malloc here */
{
    calls++;
    return __real_malloc(n);
}
int main(void)
{
    for (int i = 0; i < 5; i++) free(malloc(100));
    char *s = malloc(10);                      /* a malloc in our code: wrapped */
    unsigned long before = calls;
    printf("calls before printf: %lu\n", before);
    printf("calls after printf:  %lu\n", calls);
    free(s);
    return 0;
}
