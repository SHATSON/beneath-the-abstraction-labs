/* bugs.c - one memory bug per command-line choice, for AddressSanitizer to diagnose (Lab 5). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int heap_overflow(void) { int *a = malloc(10 * sizeof *a); a[10] = 1; int r = a[0]; free(a); return r; }
static int use_after_free(void) { char *p = malloc(32); strcpy(p, "temporary"); free(p); return p[0]; }
static int double_free(void) { char *p = malloc(32); free(p); free(p); return 0; }
static int stack_overflow(const char *in) { char field[16]; size_t i = 0;
    while (in[i] && in[i] != ',') { field[i] = in[i]; i++; }      /* Lab 3's bug */
    field[i] = 0; return (int)strlen(field); }
static int leak(void) { char *p = malloc(4096); p[0] = 1; p = NULL; return 0; }

int main(int argc, char **argv) {
    const char *b = argc > 1 ? argv[1] : "";
    if (!strcmp(b, "heap"))   return heap_overflow();
    if (!strcmp(b, "uaf"))    return use_after_free();
    if (!strcmp(b, "double")) return double_free();
    if (!strcmp(b, "stack"))  return stack_overflow("12345678901234567,1");
    if (!strcmp(b, "leak"))   return leak();
    fprintf(stderr, "usage: bugs heap|uaf|double|stack|leak\n"); return 2;
}
