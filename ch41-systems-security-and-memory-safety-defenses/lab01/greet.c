/* greet.c - a tiny program used to compare the hardening that different build flags add (Lab 1). */
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
    char name[32];
    strcpy(name, argc > 1 ? argv[1] : "world");   /* deliberately unchecked: the defences notice */
    printf("hello, %s\n", name);
    return 0;
}
