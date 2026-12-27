/* canary.c - print this process's stack-protector reference value, from a parent and a forked child. */
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>
static unsigned long canary(void) { unsigned long v; __asm__("mov %%fs:0x28, %0" : "=r"(v)); return v; }
int main(void) {
    printf("parent %016lx\n", canary()); fflush(stdout);
    if (fork() == 0) { printf("child  %016lx\n", canary()); return 0; }
    wait(NULL); return 0;
}
