/* check.c - Lab 3 driver: parse and type-check; print every function's locals with their types. */
#include <stdio.h>
#include "sema.h"
int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: check file.tiny\n"); return 2; }
    char *src = read_file(argv[1]);
    Lexer lx; lex_init(&lx, argv[1], src); lex_all(&lx);
    Program *p = parse(&lx);
    int n = check_program(p);
    if (n) { fprintf(stderr, "%d error%s\n", n, n == 1 ? "" : "s"); return 1; }
    for (int i = 0; i < p->nfuncs; i++) {
        Func *f = p->funcs[i]; if (!f->body) continue;
        printf("%s %s(", type_str(f->ty->ret), f->name);
        for (int j = 0; j < f->nlocals; j++) {
            if (j == f->nparams) printf(")  locals:");
            printf("%s%s %s", j && j != f->nparams ? ", " : j == f->nparams ? " " : "", type_str(f->locals[j]->ty), f->locals[j]->name);
        }
        printf("%s\n", f->nlocals == f->nparams ? ")" : "");
    }
    printf("%d string literal(s); no errors\n", p->nstrs);
    return 0;
}
