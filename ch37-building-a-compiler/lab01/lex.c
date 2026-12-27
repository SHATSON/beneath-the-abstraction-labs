/* lex.c - the lexer: source text -> tokens, each with a line and column for error messages. */
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lex.h"

static const char *names[] = {
    "end of file", "integer", "string", "identifier",
    "'int'", "'char'", "'void'", "'if'", "'else'", "'while'", "'for'", "'return'", "'extern'",
    "'('", "')'", "'{'", "'}'", "'['", "']'", "','", "';'",
    "'+'", "'-'", "'*'", "'/'", "'%'", "'&'", "'!'",
    "'='", "'=='", "'!='", "'<'", "'<='", "'>'", "'>='", "'&&'", "'||'",
};
const char *tok_name(TokKind k) { return names[k]; }

/* Print "file:line:col: error: msg", the source line, and a caret under the column. */
_Noreturn void error_at(const char *file, const char *src, Pos pos, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    fprintf(stderr, "%s:%d:%d: error: ", file, pos.line, pos.col);
    vfprintf(stderr, fmt, ap); fputc('\n', stderr); va_end(ap);
    const char *line = src;
    for (int l = 1; l < pos.line && *line; line++) if (*line == '\n') l++;
    const char *end = strchr(line, '\n'); if (!end) end = line + strlen(line);
    fprintf(stderr, "%5d | %.*s\n      | %*s^\n", pos.line, (int)(end - line), line, pos.col - 1, "");
    exit(1);
}

char *read_file(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    char *buf = malloc(n + 1);
    if (fread(buf, 1, n, f) != (size_t)n) { perror(path); exit(1); }
    buf[n] = 0; fclose(f); return buf;
}

void lex_init(Lexer *lx, const char *file, const char *src) {
    memset(lx, 0, sizeof *lx);
    lx->file = file; lx->src = lx->p = src; lx->pos = (Pos){1, 1};
}

static void advance(Lexer *lx) {                 /* consume one character, tracking line and column */
    if (*lx->p == '\n') { lx->pos.line++; lx->pos.col = 1; } else lx->pos.col++;
    lx->p++;
}

static void push(Lexer *lx, Token t) {
    if (lx->ntoks == lx->cap) { lx->cap = lx->cap ? 2 * lx->cap : 256; lx->toks = realloc(lx->toks, lx->cap * sizeof(Token)); }
    lx->toks[lx->ntoks++] = t;
}

static const struct { const char *kw; TokKind k; } keywords[] = {
    {"int", T_INT}, {"char", T_CHAR}, {"void", T_VOID}, {"if", T_IF}, {"else", T_ELSE},
    {"while", T_WHILE}, {"for", T_FOR}, {"return", T_RETURN}, {"extern", T_EXTERN},
};

static int escape(Lexer *lx) {                    /* after a backslash: \n \t \0 \\ \' \" */
    Pos at = lx->pos; char c = *lx->p; advance(lx);
    switch (c) {
    case 'n': return '\n'; case 't': return '\t'; case '0': return 0;
    case '\\': return '\\'; case '\'': return '\''; case '"': return '"';
    default: error_at(lx->file, lx->src, at, "unknown escape sequence '\\%c'", c);
    }
}

static void skip_space_and_comments(Lexer *lx) {
    for (;;) {
        if (isspace((unsigned char)*lx->p)) advance(lx);
        else if (lx->p[0] == '/' && lx->p[1] == '/') while (*lx->p && *lx->p != '\n') advance(lx);
        else if (lx->p[0] == '/' && lx->p[1] == '*') {
            Pos at = lx->pos; advance(lx); advance(lx);
            while (*lx->p && !(lx->p[0] == '*' && lx->p[1] == '/')) advance(lx);
            if (!*lx->p) error_at(lx->file, lx->src, at, "unterminated comment");
            advance(lx); advance(lx);
        } else return;
    }
}

void lex_all(Lexer *lx) {
    for (;;) {
        skip_space_and_comments(lx);
        Token t = {0}; t.pos = lx->pos; t.start = lx->p;
        char c = *lx->p;
        if (!c) { t.kind = T_EOF; push(lx, t); return; }
        if (isdigit((unsigned char)c)) {
            t.kind = T_INT_LIT;
            while (isdigit((unsigned char)*lx->p)) {
                int d = *lx->p - '0';
                if (t.ival > (INT64_MAX - d) / 10) error_at(lx->file, lx->src, t.pos, "integer literal is too large");
                t.ival = t.ival * 10 + d; advance(lx);
            }
            if (isalpha((unsigned char)*lx->p) || *lx->p == '_')
                error_at(lx->file, lx->src, lx->pos, "invalid suffix '%c' on integer literal", *lx->p);
        } else if (isalpha((unsigned char)c) || c == '_') {
            t.kind = T_IDENT;
            while (isalnum((unsigned char)*lx->p) || *lx->p == '_') advance(lx);
            for (size_t i = 0; i < sizeof keywords / sizeof *keywords; i++)
                if ((int)strlen(keywords[i].kw) == lx->p - t.start && !strncmp(t.start, keywords[i].kw, lx->p - t.start))
                    t.kind = keywords[i].k;
        } else if (c == '\'') {                    /* a character literal is an integer */
            advance(lx); t.kind = T_INT_LIT;
            if (*lx->p == '\\') { advance(lx); t.ival = escape(lx); }
            else if (*lx->p == '\'' || *lx->p == '\n' || !*lx->p) error_at(lx->file, lx->src, t.pos, "empty character literal");
            else { t.ival = (unsigned char)*lx->p; advance(lx); }
            if (*lx->p != '\'') error_at(lx->file, lx->src, t.pos, "unterminated character literal");
            advance(lx);
        } else if (c == '"') {
            advance(lx); t.kind = T_STR; t.str = malloc(strlen(lx->p) + 1);
            while (*lx->p != '"') {
                if (!*lx->p || *lx->p == '\n') error_at(lx->file, lx->src, t.pos, "unterminated string literal");
                if (*lx->p == '\\') { advance(lx); t.str[t.slen++] = escape(lx); }
                else { t.str[t.slen++] = *lx->p; advance(lx); }
            }
            t.str[t.slen] = 0; advance(lx);
        } else {
            static const struct { const char *s; TokKind k; } ops[] = {      /* longest first */
                {"==", T_EQ}, {"!=", T_NE}, {"<=", T_LE}, {">=", T_GE}, {"&&", T_ANDAND}, {"||", T_OROR},
                {"(", T_LPAREN}, {")", T_RPAREN}, {"{", T_LBRACE}, {"}", T_RBRACE}, {"[", T_LBRACKET},
                {"]", T_RBRACKET}, {",", T_COMMA}, {";", T_SEMI}, {"+", T_PLUS}, {"-", T_MINUS},
                {"*", T_STAR}, {"/", T_SLASH}, {"%", T_PERCENT}, {"&", T_AMP}, {"!", T_BANG},
                {"=", T_ASSIGN}, {"<", T_LT}, {">", T_GT},
            };
            size_t i;
            for (i = 0; i < sizeof ops / sizeof *ops; i++)
                if (!strncmp(lx->p, ops[i].s, strlen(ops[i].s))) break;
            if (i == sizeof ops / sizeof *ops)
                error_at(lx->file, lx->src, t.pos, isprint((unsigned char)c) ? "unexpected character '%c'" : "unexpected byte 0x%02x", (unsigned char)c);
            t.kind = ops[i].k;
            for (size_t n = strlen(ops[i].s); n; n--) advance(lx);
        }
        t.len = lx->p - t.start;
        push(lx, t);
    }
}
