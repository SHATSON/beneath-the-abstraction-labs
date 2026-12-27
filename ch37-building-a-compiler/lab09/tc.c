/* tc.c - the compiler driver.
     tc [-O0|-O1] [--stack] [--target=riscv64] [--log] file.tiny > file.s
   --stack uses Lab 5's stack-machine code generator; otherwise the IR pipeline of Labs 6-9 runs:
   lower, SSA (and at -O1 optimise), leave SSA, allocate registers, emit x86-64 or RISC-V. */
#include <stdio.h>
#include <string.h>
#include "regalloc.h"
void gen_stack(Program *p, FILE *out);
void gen_x86_func(IFunc *f, FILE *out, FILE *log);
void gen_x86_data(Program *p, FILE *out);
void gen_rv_func(IFunc *f, FILE *out, FILE *log);
void gen_rv_data(Program *p, FILE *out);
int main(int argc, char **argv) {
    int level = 1, stack = 0, log = 0, rv = 0; const char *file = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-O0")) level = 0; else if (!strcmp(argv[i], "-O1")) level = 1;
        else if (!strcmp(argv[i], "--stack")) stack = 1; else if (!strcmp(argv[i], "--log")) log = 1;
        else if (!strcmp(argv[i], "--target=riscv64")) rv = 1;
        else file = argv[i];
    }
    if (!file) { fprintf(stderr, "usage: tc [-O0|-O1] [--stack] [--target=riscv64] [--log] file.tiny > file.s\n"); return 2; }
    char *src = read_file(file);
    Lexer lx; lex_init(&lx, file, src); lex_all(&lx);
    Program *p = parse(&lx);
    int n = check_program(p);
    if (n) { fprintf(stderr, "%d error%s\n", n, n == 1 ? "" : "s"); return 1; }
    if (stack) { gen_stack(p, stdout); return 0; }
    IProgram *ip = lower_program(p);
    if (rv) gen_rv_data(p, stdout); else gen_x86_data(p, stdout);
    for (int i = 0; i < ip->nfuncs; i++) {
        optimize(ip->funcs[i], level, log ? stderr : NULL);
        if (rv) gen_rv_func(ip->funcs[i], stdout, log ? stderr : NULL);
        else gen_x86_func(ip->funcs[i], stdout, log ? stderr : NULL);
    }
    printf("\t.section .note.GNU-stack,\"\",@progbits\n");
    return 0;
}
