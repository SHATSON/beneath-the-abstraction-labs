/* astdump.c - Lab 2 driver: parse a file and print its syntax tree. */
#include <stdio.h>
#include "ast.h"
int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: astdump file.tiny\n"); return 2; }
    char *src = read_file(argv[1]);
    Lexer lx; lex_init(&lx, argv[1], src); lex_all(&lx);
    dump_program(parse(&lx));
    return 0;
}
