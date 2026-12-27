/* hello.c - the same C program for three architectures. */
#include <stdio.h>
#include <sys/utsname.h>

int main(void)
{
    struct utsname u;
    uname(&u);
    printf("Hello from %s (sizeof(long) = %zu, sizeof(void *) = %zu)\n",
           u.machine, sizeof(long), sizeof(void *));
    return 0;
}
