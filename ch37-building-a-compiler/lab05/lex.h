/* lex.h - tokens for Tiny, a small C-like language, and the lexer's interface. */
#ifndef LEX_H
#define LEX_H
#include <stdint.h>

typedef enum {
    T_EOF, T_INT_LIT, T_STR, T_IDENT,
    T_INT, T_CHAR, T_VOID, T_IF, T_ELSE, T_WHILE, T_FOR, T_RETURN, T_EXTERN,   /* keywords */
    T_LPAREN, T_RPAREN, T_LBRACE, T_RBRACE, T_LBRACKET, T_RBRACKET, T_COMMA, T_SEMI,
    T_PLUS, T_MINUS, T_STAR, T_SLASH, T_PERCENT, T_AMP, T_BANG,
    T_ASSIGN, T_EQ, T_NE, T_LT, T_LE, T_GT, T_GE, T_ANDAND, T_OROR,
} TokKind;

typedef struct { int line, col; } Pos;

typedef struct {
    TokKind kind;
    Pos pos;
    const char *start; int len;      /* the token's text in the source buffer */
    int64_t ival;                    /* T_INT_LIT and character literals */
    char *str; int slen;             /* T_STR: the decoded bytes */
} Token;

typedef struct {
    const char *file, *src, *p;
    Pos pos;
    Token *toks; int ntoks, cap;
} Lexer;

void lex_init(Lexer *lx, const char *file, const char *src);
void lex_all(Lexer *lx);                       /* fills lx->toks, ending with T_EOF */
const char *tok_name(TokKind k);
_Noreturn void error_at(const char *file, const char *src, Pos pos, const char *fmt, ...);
char *read_file(const char *path);
#endif
