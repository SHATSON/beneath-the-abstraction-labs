/* opt.c - Lab 7 driver: lower, convert to SSA (-O0) or SSA plus optimisations (-O1), print, run. */
#include <stdio.h>
#include <string.h>
#include "ir.h"
int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: opt -O0|-O1 file.tiny [--print] [--run]\n"); return 2; }
    int level = !strcmp(argv[1], "-O1");
    char *src = read_file(argv[2]);
    Lexer lx; lex_init(&lx, argv[2], src); lex_all(&lx);
    Program *p = parse(&lx);
    if (check_program(p)) return 1;
    IProgram *ip = lower_program(p);
    int print = 0, run = 0;
    for (int i = 3; i < argc; i++) { print |= !strcmp(argv[i], "--print"); run |= !strcmp(argv[i], "--run"); }
    for (int i = 0; i < ip->nfuncs; i++) optimize(ip->funcs[i], level, stderr);
    if (print) for (int i = 0; i < ip->nfuncs; i++) print_ifunc(ip->funcs[i], stdout);
    if (run) { long long r = interp_program(ip); printf("main returned %lld\n", r); }
    return 0;
}
