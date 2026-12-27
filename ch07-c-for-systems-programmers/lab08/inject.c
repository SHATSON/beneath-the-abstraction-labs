/* inject.c - fault injection with the linker's --wrap option: calls to malloc and fopen
 * from our code go to __wrap_malloc / __wrap_fopen, which fail on the Nth call. */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

int fail_at = -1;                  /* which call fails (0-based); -1 = none */
int calls;                         /* calls seen so far */

void *__real_malloc(size_t n);
FILE *__real_fopen(const char *p, const char *m);

static int should_fail(void) { return calls++ == fail_at; }

void *__wrap_malloc(size_t n)
{
    if (should_fail()) { errno = ENOMEM; return NULL; }
    return __real_malloc(n);
}
FILE *__wrap_fopen(const char *p, const char *m)
{
    if (should_fail()) { errno = EMFILE; return NULL; }
    return __real_fopen(p, m);
}
