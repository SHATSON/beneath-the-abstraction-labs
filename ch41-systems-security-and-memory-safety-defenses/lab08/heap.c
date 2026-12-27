/* heap.c - heap misuse that glibc's allocator checks for itself, without any sanitizer (Lab 8). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    const char *c = argc > 1 ? argv[1] : "";
    char *a = malloc(40), *b = malloc(40);
    if (!strcmp(c, "double")) { free(a); free(a); }                 /* immediate double free */
    if (!strcmp(c, "aba"))    { free(a); free(b); free(a); }        /* double free with one in between */
    if (!strcmp(c, "overflow")) { memset(a, 'A', 56); free(b); free(a); }   /* write past a into b's header */
    if (!strcmp(c, "stale")) {                                      /* read a block after freeing it */
        memset(a, 'S', 40); free(a);
        uint64_t *w = (uint64_t *)a;
        printf("a=%p  a>>12=0x%lx\nafter free: word0=0x%016lx word1=0x%016lx word2=0x%016lx\n",
               (void *)a, (uint64_t)(uintptr_t)a >> 12, w[0], w[1], w[2]);
    }
    puts("reached the end");
    return 0;
}
