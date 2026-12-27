/* many.c: one million getppid() system calls */
#include <unistd.h>
#include <stdio.h>
int main(void) { long s = 0; for (int i = 0; i < 1000000; i++) s += getppid(); printf("%d\n", s > 0); return 0; }
