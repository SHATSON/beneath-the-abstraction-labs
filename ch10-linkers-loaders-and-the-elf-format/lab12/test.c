/* test.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc, char **argv)
{
    char *heap = malloc(64);
    strcpy(heap, "heap works");
    printf("hello from a program we loaded ourselves: argc=%d argv[1]=%s HOME=%s, %s\n",
           argc, argc > 1 ? argv[1] : "(none)", getenv("HOME"), heap);
    free(heap);
    return 7;
}
