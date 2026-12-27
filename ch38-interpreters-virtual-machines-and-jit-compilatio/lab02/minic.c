/* minic.c - Lab 2: compile a Mini program to stack bytecode.
       minic prog.mini            print the disassembly
       minic prog.mini -o x.mbc   write the bytecode to a file (read by Labs 3, 4 and 10) */
#include <stdio.h>
#include <string.h>
#include "front.h"
#include "bc.h"

int main(int argc, char **argv) {
    const char *in = NULL, *out = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
        else in = argv[i];
    }
    if (!in) { fprintf(stderr, "usage: minic prog.mini [-o prog.mbc]\n"); return 2; }
    BcProgram *bp = compile_stack(parse_program(read_file(in), in));
    if (out) bc_write(bp, out); else bc_disassemble(bp, stdout);
    return 0;
}
