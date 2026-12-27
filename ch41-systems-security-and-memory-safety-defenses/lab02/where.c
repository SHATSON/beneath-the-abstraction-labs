/* where.c - print where the kernel and loader placed each part of this process (Lab 2).
 * With "fork", it also prints the same addresses from a forked child. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

static int data_var = 1;

static void report(const char *who) {
    int stack_var;
    void *heap = malloc(64);
    void *map = mmap(NULL, 4096, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    printf("%s code=%p data=%p heap=%p stack=%p libc=%p mmap=%p\n", who,
           (void *)report, (void *)&data_var, heap, (void *)&stack_var, (void *)printf, map);
    fflush(stdout);
}

int main(int argc, char **argv) {
    report("parent");
    if (argc > 1 && strcmp(argv[1], "fork") == 0) {
        if (fork() == 0) { report("child "); _exit(0); }
        wait(NULL);
    }
    return 0;
}
