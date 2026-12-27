/* parse.c - recursive descent for declarations and statements, Pratt parsing for expressions. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ast.h"

typedef struct { Lexer *lx; int i; } Parser;
static Token *peek(Parser *ps) { return &ps->lx->toks[ps->i]; }
static Token *next(Parser *ps) { Token *t = peek(ps); if (t->kind != T_EOF) ps->i++; return t; }
static int at(Parser *ps, TokKind k) { return peek(ps)->kind == k; }
static int accept(Parser *ps, TokKind k) { if (at(ps, k)) { next(ps); return 1; } return 0; }
_Noreturn static void fail(Parser *ps, Token *t, const char *what) {
    if (t->kind == T_IDENT || t->kind == T_INT_LIT)
        error_at(ps->lx->file, ps->lx->src, t->pos, "expected %s, found '%.*s'", what, t->len, t->start);
    error_at(ps->lx->file, ps->lx->src, t->pos, "expected %s, found %s", what, tok_name(t->kind));
}
static Token *expect(Parser *ps, TokKind k) {
    if (at(ps, k)) return next(ps);
    if (k == T_SEMI && ps->i > 0) {                  /* point just past the previous token, where the ';' belongs */
        Token *prev = &ps->lx->toks[ps->i - 1];
        Pos after = {prev->pos.line, prev->pos.col + prev->len};
        error_at(ps->lx->file, ps->lx->src, after, "expected ';' after %.*s", prev->len, prev->start);
    }
    fail(ps, peek(ps), tok_name(k));
}
static char *ident(Parser *ps) {
    Token *t = peek(ps);
    if (t->kind != T_IDENT) fail(ps, t, "an identifier");
    next(ps); return strndup(t->start, t->len);
}
static Node *new_node(NodeKind k, Pos pos) { Node *n = calloc(1, sizeof *n); n->kind = k; n->pos = pos; return n; }

/* ---- types: int, char, void, then any number of '*' ---- */
static int at_type(Parser *ps) { return at(ps, T_INT) || at(ps, T_CHAR) || at(ps, T_VOID); }
static Type *base_type(Parser *ps) {
    Token *t = next(ps); Type *ty = t->kind == T_INT ? ty_int : t->kind == T_CHAR ? ty_char : t->kind == T_VOID ? ty_void : NULL;
    if (!ty) fail(ps, t, "a type");
    while (accept(ps, T_STAR)) ty = ptr_to(ty);
    return ty;
}
static Type *array_suffix(Parser *ps, Type *ty) {
    if (!accept(ps, T_LBRACKET)) return ty;
    Token *n = expect(ps, T_INT_LIT);
    if (n->ival <= 0) error_at(ps->lx->file, ps->lx->src, n->pos, "array length must be positive");
    expect(ps, T_RBRACKET);
    return array_of(array_suffix(ps, ty), (int)n->ival);
}

/* ---- expressions: Pratt parsing ----
   Each binary operator has a binding power; parse_expr(min) keeps absorbing operators that bind at
   least as tightly as min.  Left-associative operators recurse with bp + 1, right-associative with bp. */
static int infix_bp(TokKind k) {
    switch (k) {
    case T_ASSIGN: return 1;
    case T_OROR: return 2;  case T_ANDAND: return 3;
    case T_EQ: case T_NE: return 4;
    case T_LT: case T_LE: case T_GT: case T_GE: return 5;
    case T_PLUS: case T_MINUS: return 6;
    case T_STAR: case T_SLASH: case T_PERCENT: return 7;
    default: return 0;               /* not an infix operator: stop */
    }
}
enum { BP_PREFIX = 8 };
static Node *parse_expr(Parser *ps, int min_bp);

static Node *primary(Parser *ps) {
    Token *t = next(ps); Node *n;
    switch (t->kind) {
    case T_INT_LIT: n = new_node(N_NUM, t->pos); n->val = t->ival; return n;
    case T_STR: n = new_node(N_STR, t->pos); n->str = t->str; n->slen = t->slen; return n;
    case T_LPAREN: n = parse_expr(ps, 1); expect(ps, T_RPAREN); return n;
    case T_IDENT:
        if (at(ps, T_LPAREN)) {                        /* a call */
            n = new_node(N_CALL, t->pos); n->name = strndup(t->start, t->len); next(ps);
            if (!at(ps, T_RPAREN)) do PUSH(n->kids, n->nkids, parse_expr(ps, 2)); while (accept(ps, T_COMMA));
            expect(ps, T_RPAREN); return n;
        }
        n = new_node(N_VAR, t->pos); n->name = strndup(t->start, t->len); return n;
    case T_MINUS: n = new_node(N_NEG, t->pos);   n->lhs = parse_expr(ps, BP_PREFIX); return n;
    case T_BANG:  n = new_node(N_NOT, t->pos);   n->lhs = parse_expr(ps, BP_PREFIX); return n;
    case T_AMP:   n = new_node(N_ADDR, t->pos);  n->lhs = parse_expr(ps, BP_PREFIX); return n;
    case T_STAR:  n = new_node(N_DEREF, t->pos); n->lhs = parse_expr(ps, BP_PREFIX); return n;
    default: fail(ps, t, "an expression");
    }
}

static Node *postfix(Parser *ps) {
    Node *n = primary(ps);
    while (at(ps, T_LBRACKET)) {                      /* a[i], binding tighter than any prefix operator */
        Node *ix = new_node(N_INDEX, next(ps)->pos);
        ix->lhs = n; ix->rhs = parse_expr(ps, 1); expect(ps, T_RBRACKET); n = ix;
    }
    return n;
}

static Node *parse_expr(Parser *ps, int min_bp) {
    Node *lhs = postfix(ps);
    for (;;) {
        Token *op = peek(ps); int bp = infix_bp(op->kind);
        if (bp == 0 || bp < min_bp) return lhs;
        next(ps);
        int right_assoc = op->kind == T_ASSIGN;
        Node *rhs = parse_expr(ps, right_assoc ? bp : bp + 1);
        NodeKind k = op->kind == T_ASSIGN ? N_ASSIGN : op->kind == T_ANDAND ? N_AND : op->kind == T_OROR ? N_OR : N_BINOP;
        Node *n = new_node(k, op->pos); n->op = op->kind; n->lhs = lhs; n->rhs = rhs; lhs = n;
    }
}

/* ---- statements ---- */
static Node *statement(Parser *ps);
static Node *declaration(Parser *ps) {              /* int x = 1;  char *s;  int a[10]; */
    Pos pos = peek(ps)->pos; Type *ty = base_type(ps);
    Node *n = new_node(N_DECL, pos); n->name = ident(ps);
    n->decl_ty = array_suffix(ps, ty);
    if (accept(ps, T_ASSIGN)) n->init = parse_expr(ps, 2);
    expect(ps, T_SEMI); return n;
}
static Node *block(Parser *ps) {
    Node *n = new_node(N_BLOCK, expect(ps, T_LBRACE)->pos);
    while (!at(ps, T_RBRACE)) {
        if (at(ps, T_EOF)) fail(ps, peek(ps), "'}'");
        PUSH(n->kids, n->nkids, at_type(ps) ? declaration(ps) : statement(ps));
    }
    next(ps); return n;
}
static Node *statement(Parser *ps) {
    Token *t = peek(ps); Node *n;
    switch (t->kind) {
    case T_LBRACE: return block(ps);
    case T_IF:
        n = new_node(N_IF, next(ps)->pos); expect(ps, T_LPAREN); n->cond = parse_expr(ps, 1); expect(ps, T_RPAREN);
        n->then = statement(ps); if (accept(ps, T_ELSE)) n->els = statement(ps); return n;
    case T_WHILE:
        n = new_node(N_WHILE, next(ps)->pos); expect(ps, T_LPAREN); n->cond = parse_expr(ps, 1); expect(ps, T_RPAREN);
        n->body = statement(ps); return n;
    case T_FOR:
        n = new_node(N_FOR, next(ps)->pos); expect(ps, T_LPAREN);
        if (!at(ps, T_SEMI)) n->init = parse_expr(ps, 1);
        expect(ps, T_SEMI);
        if (!at(ps, T_SEMI)) n->cond = parse_expr(ps, 1);
        expect(ps, T_SEMI);
        if (!at(ps, T_RPAREN)) n->step = parse_expr(ps, 1);
        expect(ps, T_RPAREN); n->body = statement(ps); return n;
    case T_RETURN:
        n = new_node(N_RETURN, next(ps)->pos); if (!at(ps, T_SEMI)) n->lhs = parse_expr(ps, 1);
        expect(ps, T_SEMI); return n;
    default:
        if (at_type(ps)) error_at(ps->lx->file, ps->lx->src, t->pos, "a declaration is not allowed here; wrap it in { }");
        n = new_node(N_EXPR, t->pos); n->lhs = parse_expr(ps, 1); expect(ps, T_SEMI); return n;
    }
}

/* ---- top level: functions, extern declarations, globals ---- */
Program *parse(Lexer *lx) {
    Parser ps = {lx, 0};
    Program *prog = calloc(1, sizeof *prog); prog->file = lx->file; prog->src = lx->src;
    while (!at(&ps, T_EOF)) {
        int is_extern = accept(&ps, T_EXTERN);
        if (!at_type(&ps)) fail(&ps, peek(&ps), "a declaration");
        Pos pos = peek(&ps)->pos; Type *ty = base_type(&ps); char *name = ident(&ps);
        if (accept(&ps, T_LPAREN)) {
            Func *f = calloc(1, sizeof *f); f->name = name; f->pos = pos;
            Type *ft = calloc(1, sizeof *ft); ft->kind = TY_FUNC; ft->ret = ty; f->ty = ft;
            if (at(&ps, T_VOID) && ps.lx->toks[ps.i + 1].kind == T_RPAREN) next(&ps);   /* f(void) */
            else if (!at(&ps, T_RPAREN)) do {
                Var *v = calloc(1, sizeof *v); v->pos = peek(&ps)->pos;
                v->ty = base_type(&ps); v->name = ident(&ps); v->is_param = 1;
                PUSH(f->params, f->nparams, v); PUSH(ft->params, ft->nparams, v->ty);
            } while (accept(&ps, T_COMMA));
            expect(&ps, T_RPAREN);
            if (is_extern || at(&ps, T_SEMI)) expect(&ps, T_SEMI); else f->body = block(&ps);
            PUSH(prog->funcs, prog->nfuncs, f);
        } else {
            Var *v = calloc(1, sizeof *v); v->name = name; v->pos = pos; v->is_global = 1;
            v->ty = array_suffix(&ps, ty); expect(&ps, T_SEMI);
            PUSH(prog->globals, prog->nglobals, v);
        }
    }
    return prog;
}

/* ---- S-expression dump ---- */
static const char *opstr(TokKind k) { static char b[8]; const char *s = tok_name(k); snprintf(b, sizeof b, "%.*s", (int)strlen(s) - 2, s + 1); return b; }
static void dump(Node *n, int ind);
static void line(int ind) { printf("\n%*s", ind, ""); }
static void dump(Node *n, int ind) {
    if (!n) { printf("()"); return; }
    switch (n->kind) {
    case N_NUM: printf("%lld", (long long)n->val); return;
    case N_STR: printf("\"...%d bytes\"", n->slen); return;
    case N_VAR: printf("%s", n->name); return;
    case N_BINOP: printf("(%s ", opstr(n->op)); dump(n->lhs, ind); printf(" "); dump(n->rhs, ind); printf(")"); return;
    case N_AND: case N_OR: printf("(%s ", n->kind == N_AND ? "&&" : "||"); dump(n->lhs, ind); printf(" "); dump(n->rhs, ind); printf(")"); return;
    case N_ASSIGN: printf("(= "); dump(n->lhs, ind); printf(" "); dump(n->rhs, ind); printf(")"); return;
    case N_NEG: case N_NOT: case N_ADDR: case N_DEREF:
        printf("(%s ", n->kind == N_NEG ? "neg" : n->kind == N_NOT ? "!" : n->kind == N_ADDR ? "&" : "*"); dump(n->lhs, ind); printf(")"); return;
    case N_INDEX: printf("(index "); dump(n->lhs, ind); printf(" "); dump(n->rhs, ind); printf(")"); return;
    case N_CALL: printf("(call %s", n->name); for (int i = 0; i < n->nkids; i++) { printf(" "); dump(n->kids[i], ind); } printf(")"); return;
    case N_BLOCK: printf("(block"); for (int i = 0; i < n->nkids; i++) { line(ind + 2); dump(n->kids[i], ind + 2); } printf(")"); return;
    case N_IF: printf("(if "); dump(n->cond, ind); line(ind + 2); dump(n->then, ind + 2);
               if (n->els) { line(ind + 2); dump(n->els, ind + 2); } printf(")"); return;
    case N_WHILE: printf("(while "); dump(n->cond, ind); line(ind + 2); dump(n->body, ind + 2); printf(")"); return;
    case N_FOR: printf("(for "); dump(n->init, ind); printf(" "); dump(n->cond, ind); printf(" "); dump(n->step, ind);
                line(ind + 2); dump(n->body, ind + 2); printf(")"); return;
    case N_RETURN: printf("(return "); dump(n->lhs, ind); printf(")"); return;
    case N_EXPR: dump(n->lhs, ind); return;
    case N_DECL: printf("(decl %s %s", type_str(n->decl_ty), n->name); if (n->init) { printf(" "); dump(n->init, ind); } printf(")"); return;
    }
}
void dump_program(Program *p) {
    for (int i = 0; i < p->nglobals; i++) printf("(global %s %s)\n", type_str(p->globals[i]->ty), p->globals[i]->name);
    for (int i = 0; i < p->nfuncs; i++) {
        Func *f = p->funcs[i];
        printf("(%s %s %s (", f->body ? "func" : "extern", type_str(f->ty->ret), f->name);
        for (int j = 0; j < f->nparams; j++) printf("%s%s %s", j ? " " : "", type_str(f->params[j]->ty), f->params[j]->name);
        printf(")");
        if (f->body) { line(2); dump(f->body, 2); }
        printf(")\n");
    }
}
