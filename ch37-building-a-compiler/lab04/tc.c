/* tc.c - the compiler driver: tc file.tiny > file.s */
#include <stdio.h>
#include <string.h>
#include "sema.h"
void gen_stack(Program *p, FILE *out);
int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: tc file.tiny > file.s\n"); return 2; }
    char *src = read_file(argv[1]);
    Lexer lx; lex_init(&lx, argv[1], src); lex_all(&lx);
    Program *p = parse(&lx);
    int n = check_program(p);
    if (n) { fprintf(stderr, "%d error%s\n", n, n == 1 ? "" : "s"); return 1; }
    gen_stack(p, stdout);
    return 0;
}
