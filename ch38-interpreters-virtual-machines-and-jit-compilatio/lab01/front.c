/* front.c - lexer, recursive-descent parser and resolver for Mini (see front.h). */
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "front.h"

#define PUSH(arr, n, x) do { arr = realloc(arr, ((n) + 1) * sizeof *(arr)); (arr)[(n)++] = (x); } while (0)

/* ---------- lexer ---------- */
typedef enum { T_EOF, T_NUM, T_NAME, T_FN, T_VAR, T_IF, T_ELSE, T_WHILE, T_RETURN, T_PRINT, T_PUNCT } TokKind;
static const char *src, *p, *fname;
static int line;
static TokKind tok; static int64_t tnum; static char tname[64]; static char tpunct[3];

static void die(const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    fprintf(stderr, "%s:%d: error: ", fname, line); vfprintf(stderr, fmt, ap); fputc('\n', stderr);
    exit(1);
}

static void next(void) {
    for (;;) {                                         /* skip spaces and // comments */
        while (isspace((unsigned char)*p)) { if (*p == '\n') line++; p++; }
        if (p[0] == '/' && p[1] == '/') { while (*p && *p != '\n') p++; continue; }
        break;
    }
    if (!*p) { tok = T_EOF; return; }
    if (isdigit((unsigned char)*p)) { tnum = 0; while (isdigit((unsigned char)*p)) tnum = tnum * 10 + (*p++ - '0'); tok = T_NUM; return; }
    if (isalpha((unsigned char)*p) || *p == '_') {
        int n = 0;
        while (isalnum((unsigned char)*p) || *p == '_') { if (n < 63) tname[n++] = *p; p++; }
        tname[n] = 0;
        static const struct { const char *s; TokKind k; } kw[] = {
            {"fn", T_FN}, {"var", T_VAR}, {"if", T_IF}, {"else", T_ELSE}, {"while", T_WHILE}, {"return", T_RETURN}, {"print", T_PRINT}};
        tok = T_NAME;
        for (size_t i = 0; i < sizeof kw / sizeof kw[0]; i++) if (!strcmp(tname, kw[i].s)) tok = kw[i].k;
        return;
    }
    static const char *two[] = {"==", "!=", "<=", ">=", "&&", "||"};
    for (size_t i = 0; i < 6; i++) if (p[0] == two[i][0] && p[1] == two[i][1]) { memcpy(tpunct, two[i], 3); p += 2; tok = T_PUNCT; return; }
    if (strchr("+-*/%<>=!(){},;", *p)) { tpunct[0] = *p++; tpunct[1] = 0; tok = T_PUNCT; return; }
    die("unexpected character '%c'", *p);
}
static int is(const char *s) { return tok == T_PUNCT && !strcmp(tpunct, s); }
static void expect(const char *s) { if (!is(s)) die("expected '%s'", s); next(); }

/* ---------- names ---------- */
static Program *prog;
static Func *cur;                                      /* the function being parsed; prog->funcs[0] at top level */
static Node **calls; static int ncalls;                /* calls to resolve once every function is known */

static int find(const char **names, int n, const char *s) { for (int i = 0; i < n; i++) if (!strcmp(names[i], s)) return i; return -1; }
static int declare(const char *s) {                    /* var s: a local in a function, a global at top level */
    if (cur == prog->funcs[0]) { int g = find(prog->globals, prog->nglobals, s); if (g < 0) { PUSH(prog->globals, prog->nglobals, strdup(s)); g = prog->nglobals - 1; } return g; }
    int l = find(cur->localnames, cur->nlocals, s);
    if (l < 0) { PUSH(cur->localnames, cur->nlocals, strdup(s)); l = cur->nlocals - 1; }
    return l;
}

static Node *mk(Kind k) { Node *n = calloc(1, sizeof *n); n->kind = k; n->line = line; return n; }
static Node *var_ref(const char *s, Node *value) {     /* a read (value == NULL) or a write of variable s */
    Node *n;
    int l = cur == prog->funcs[0] ? -1 : find(cur->localnames, cur->nlocals, s);
    if (l >= 0) { n = mk(value ? N_SETLOCAL : N_LOCAL); n->slot = l; }
    else {
        int g = find(prog->globals, prog->nglobals, s);
        if (g < 0) die("undefined variable '%s'", s);
        n = mk(value ? N_SETGLOBAL : N_GLOBAL); n->slot = g;
    }
    n->name = strdup(s); n->a = value;
    return n;
}

/* ---------- expressions: precedence climbing ---------- */
static Node *expr(void);
static Node *primary(void) {
    if (tok == T_NUM) { Node *n = mk(N_NUM); n->num = tnum; next(); return n; }
    if (tok == T_NAME) {
        char s[64]; strcpy(s, tname); next();
        if (is("(")) {                                 /* call */
            Node *n = mk(N_CALL); n->name = strdup(s); next();
            if (!is(")")) for (;;) { PUSH(n->kids, n->nkids, expr()); if (!is(",")) break; next(); }
            expect(")");
            PUSH(calls, ncalls, n);
            return n;
        }
        return var_ref(s, NULL);
    }
    if (is("(")) { next(); Node *n = expr(); expect(")"); return n; }
    if (is("-")) { next(); Node *n = mk(N_NEG); n->a = primary(); return n; }
    if (is("!")) { next(); Node *n = mk(N_NOT); n->a = primary(); return n; }
    die("expected an expression");
    return NULL;
}
static int prec(BinOp *op) {                           /* binding power of the current token, 0 if not binary */
    static const struct { const char *s; int prec; BinOp op; } t[] = {
        {"*", 5, OP_MUL}, {"/", 5, OP_DIV}, {"%", 5, OP_MOD}, {"+", 4, OP_ADD}, {"-", 4, OP_SUB},
        {"<", 3, OP_LT}, {"<=", 3, OP_LE}, {">", 3, OP_GT}, {">=", 3, OP_GE}, {"==", 3, OP_EQ}, {"!=", 3, OP_NE},
        {"&&", 2, 0}, {"||", 1, 0}};
    if (tok != T_PUNCT) return 0;
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) if (!strcmp(tpunct, t[i].s)) { *op = t[i].op; return t[i].prec; }
    return 0;
}
static Node *binary(int min) {
    Node *l = primary();
    BinOp op; int pr;
    while ((pr = prec(&op)) >= min && pr > 0) {
        int logical = is("&&") ? N_AND : is("||") ? N_OR : -1;
        next();
        Node *r = binary(pr + 1);                      /* every binary operator is left-associative */
        Node *n = mk(logical >= 0 ? (Kind)logical : N_BIN); n->op = op; n->a = l; n->b = r; l = n;
    }
    return l;
}
static Node *expr(void) { return binary(1); }

/* ---------- statements ---------- */
static Node *stmt(void);
static Node *block(void) {
    Node *n = mk(N_BLOCK); expect("{");
    while (!is("}")) { if (tok == T_EOF) die("missing '}'"); PUSH(n->kids, n->nkids, stmt()); }
    next(); return n;
}
static Node *stmt(void) {
    if (tok == T_VAR) {
        next(); if (tok != T_NAME) die("expected a variable name");
        char s[64]; strcpy(s, tname); next(); expect("=");
        Node *value = expr(); expect(";");
        declare(s);                                    /* declared after its initialiser is parsed */
        Node *n = mk(N_EXPR); n->a = var_ref(s, value); return n;
    }
    if (tok == T_IF) {
        Node *n = mk(N_IF); next(); expect("("); n->a = expr(); expect(")"); n->b = block();
        if (tok == T_ELSE) { next(); n->c = tok == T_IF ? stmt() : block(); }
        return n;
    }
    if (tok == T_WHILE) { Node *n = mk(N_WHILE); next(); expect("("); n->a = expr(); expect(")"); n->b = block(); return n; }
    if (tok == T_RETURN) {
        if (cur == prog->funcs[0]) die("return outside a function");
        Node *n = mk(N_RETURN); next(); n->a = expr(); expect(";"); return n;
    }
    if (tok == T_PRINT) { Node *n = mk(N_PRINT); next(); n->a = expr(); expect(";"); return n; }
    if (tok == T_NAME && p[strspn(p, " \t")] == '=' && p[strspn(p, " \t") + 1] != '=') {   /* assignment */
        char s[64]; strcpy(s, tname); next(); next();
        Node *value = expr(); expect(";");
        Node *n = mk(N_EXPR); n->a = var_ref(s, value); return n;
    }
    Node *n = mk(N_EXPR); n->a = expr(); expect(";"); return n;
}

static void function(void) {
    next(); if (tok != T_NAME) die("expected a function name");
    for (int i = 0; i < prog->nfuncs; i++) if (!strcmp(prog->funcs[i]->name, tname)) die("function '%s' defined twice", tname);
    Func *f = calloc(1, sizeof *f); f->name = strdup(tname); next();
    PUSH(prog->funcs, prog->nfuncs, f);
    Func *saved = cur; cur = f;
    expect("(");
    if (!is(")")) for (;;) {
        if (tok != T_NAME) die("expected a parameter name");
        if (find(f->localnames, f->nlocals, tname) >= 0) die("duplicate parameter '%s'", tname);
        PUSH(f->localnames, f->nlocals, strdup(tname)); f->nparams++; next();
        if (!is(",")) break;
        next();
    }
    expect(")");
    f->body = block();
    cur = saved;
}

Program *parse_program(const char *text, const char *filename) {
    src = p = text; fname = filename; line = 1;
    prog = calloc(1, sizeof *prog);
    Func *main_fn = calloc(1, sizeof *main_fn); main_fn->name = "<main>"; main_fn->body = mk(N_BLOCK);
    PUSH(prog->funcs, prog->nfuncs, main_fn);
    cur = main_fn;
    next();
    while (tok != T_EOF) {
        if (tok == T_FN) function();
        else PUSH(main_fn->body->kids, main_fn->body->nkids, stmt());
    }
    for (int i = 0; i < ncalls; i++) {                 /* resolve calls now that every function is known */
        Node *c = calls[i]; c->slot = -1;
        for (int j = 1; j < prog->nfuncs; j++) if (!strcmp(prog->funcs[j]->name, c->name)) c->slot = j;
        line = c->line;
        if (c->slot < 0) die("undefined function '%s'", c->name);
        if (c->nkids != prog->funcs[c->slot]->nparams) die("'%s' takes %d arguments, not %d", c->name, prog->funcs[c->slot]->nparams, c->nkids);
    }
    return prog;
}

char *read_file(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    char *s = malloc(n + 1); if (fread(s, 1, n, f) != (size_t)n) { perror(path); exit(1); }
    s[n] = 0; fclose(f); return s;
}

const char *binop_name(BinOp op) {
    static const char *n[] = {"add", "sub", "mul", "div", "mod", "lt", "le", "gt", "ge", "eq", "ne"};
    return n[op];
}
