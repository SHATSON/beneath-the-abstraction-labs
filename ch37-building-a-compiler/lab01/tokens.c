/* tokens.c - Lab 1 driver: print every token with its position. */
#include <stdio.h>
#include "lex.h"
int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: tokens file.tiny\n"); return 2; }
    char *src = read_file(argv[1]);
    Lexer lx; lex_init(&lx, argv[1], src); lex_all(&lx);
    for (int i = 0; i < lx.ntoks; i++) {
        Token *t = &lx.toks[i];
        printf("%3d:%-3d %-12s", t->pos.line, t->pos.col, tok_name(t->kind));
        if (t->kind == T_INT_LIT) printf(" %lld", (long long)t->ival);
        else if (t->kind == T_STR) {
            printf(" \"");
            for (int j = 0; j < t->slen; j++) {
                unsigned char c = t->str[j];
                if (c == '\n') printf("\\n"); else if (c >= 32 && c < 127) putchar(c); else printf("\\x%02x", c);
            }
            printf("\" (%d bytes)", t->slen);
        }
        else if (t->kind == T_IDENT) printf(" %.*s", t->len, t->start);
        putchar('\n');
    }
    return 0;
}
