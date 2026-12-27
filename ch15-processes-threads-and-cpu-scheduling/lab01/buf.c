/* buf.c - stdio buffers are copied by fork */
#include <stdio.h>
#include <unistd.h>
int main(void)
{
    printf("written once, ");        /* sits in the stdio buffer: no newline, or not a terminal */
    fork();
    printf("pid %d\n", getpid());
    return 0;                        /* each process flushes its own copy at exit */
}
