/* irdump.c - Lab 6 driver: lower to IR, print it, then run it in the IR interpreter. */
#include <stdio.h>
#include <string.h>
#include "ir.h"
int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: irdump file.tiny [--run] [--quiet]\n"); return 2; }
    char *src = read_file(argv[1]);
    Lexer lx; lex_init(&lx, argv[1], src); lex_all(&lx);
    Program *p = parse(&lx);
    if (check_program(p)) return 1;
    IProgram *ip = lower_program(p);
    int quiet = argc > 2 && !strcmp(argv[argc - 1], "--quiet"), runit = argc > 2 && !strcmp(argv[2], "--run");
    if (!quiet) for (int i = 0; i < ip->nfuncs; i++) print_ifunc(ip->funcs[i], stdout);
    if (runit) { long long r = interp_program(ip); printf("main returned %lld\n", r); }
    return 0;
}
