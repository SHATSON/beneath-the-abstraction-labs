/* sema.c - semantic analysis: resolve every name through nested scopes, give every expression a type,
   and report what is wrong in a way that helps fix it.  Unlike the parser, the checker keeps going after
   an error: the tree is complete, so it can check everything and report every problem in one run.  An
   expression that failed to check gets the type `err`, and no further error is reported about it. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sema.h"

static Program *P; static Func *cur; static int nerrors;
static Type t_err = {.kind = TY_INT, .size = 8}; static Type *ty_err = &t_err;

static void report(Pos pos, const char *kind, const char *fmt, va_list ap) {
    fprintf(stderr, "%s:%d:%d: %s: ", P->file, pos.line, pos.col, kind);
    vfprintf(stderr, fmt, ap); fputc('\n', stderr);
    const char *line = P->src;
    for (int l = 1; l < pos.line && *line; line++) if (*line == '\n') l++;
    const char *end = strchr(line, '\n'); if (!end) end = line + strlen(line);
    fprintf(stderr, "%5d | %.*s\n      | %*s^\n", pos.line, (int)(end - line), line, pos.col - 1, "");
}
static void error(Pos pos, const char *fmt, ...) { va_list ap; va_start(ap, fmt); report(pos, "error", fmt, ap); va_end(ap); nerrors++; }
static void note(Pos pos, const char *fmt, ...) { va_list ap; va_start(ap, fmt); report(pos, "note", fmt, ap); va_end(ap); }

/* ---- scopes: a stack of names; a block pushes a mark and pops back to it ---- */
typedef struct { char *name; Var *var; Func *fn; int depth; } Sym;
static Sym *syms; static int nsyms, depth;
static Sym *lookup(const char *name) {
    for (int i = nsyms - 1; i >= 0; i--) if (!strcmp(syms[i].name, name)) return &syms[i];
    return NULL;
}
static void declare(char *name, Var *v, Func *f, Pos pos) {
    for (int i = nsyms - 1; i >= 0 && syms[i].depth == depth; i--)
        if (!strcmp(syms[i].name, name)) {
            error(pos, "redefinition of '%s'", name);
            note(syms[i].var ? syms[i].var->pos : syms[i].fn->pos, "previous definition is here");
            return;
        }
    Sym s = {name, v, f, depth}; PUSH(syms, nsyms, s);
}
static int edit_distance(const char *a, const char *b) {          /* for "did you mean" */
    int la = strlen(a), lb = strlen(b), d[32][32];
    if (la > 30 || lb > 30) return 99;
    for (int i = 0; i <= la; i++) d[i][0] = i;
    for (int j = 0; j <= lb; j++) d[0][j] = j;
    for (int i = 1; i <= la; i++) for (int j = 1; j <= lb; j++) {
        int c = d[i - 1][j - 1] + (a[i - 1] != b[j - 1]);
        if (d[i - 1][j] + 1 < c) c = d[i - 1][j] + 1;
        if (d[i][j - 1] + 1 < c) c = d[i][j - 1] + 1;
        d[i][j] = c;
    }
    return d[la][lb];
}
static void undeclared(Pos pos, const char *name, int want_fn) {
    int len = strlen(name), limit = (len + 2) / 3;          /* Clang's rule of thumb: about a third of the name */
    const char *best = NULL; int bd = limit + 1;
    for (int i = 0; i < nsyms; i++) {
        if (want_fn != (syms[i].fn != NULL)) continue;
        int d = edit_distance(name, syms[i].name);
        if (d < bd && d < len) { bd = d; best = syms[i].name; }
    }
    if (best) error(pos, "use of undeclared %s '%s'; did you mean '%s'?", want_fn ? "function" : "identifier", name, best);
    else error(pos, "use of undeclared %s '%s'", want_fn ? "function" : "identifier", name);
}

/* ---- types ---- */
static Type *decay(Type *t) { return t->kind == TY_ARRAY ? ptr_to(t->base) : t; }   /* arrays become pointers in expressions */
static int same(Type *a, Type *b) {
    if (a->kind != b->kind) return 0;
    if (a->kind == TY_PTR || a->kind == TY_ARRAY) return same(a->base, b->base);
    return 1;
}
/* can a value of type `from` (an expression node) be stored in a location of type `to`? */
static int assignable(Type *to, Node *from) {
    Type *f = decay(from->ty);
    if (from->ty == ty_err) return 1;
    if (is_integer(to) && is_integer(f)) return 1;                                  /* int <-> char, truncating */
    if (to->kind == TY_PTR && f->kind == TY_PTR)
        return same(to, f) || to->base->kind == TY_VOID || f->base->kind == TY_VOID;
    if (to->kind == TY_PTR && from->kind == N_NUM && from->val == 0) return 1;     /* the null pointer */
    return 0;
}
static int is_lvalue(Node *n) {
    return (n->kind == N_VAR && n->ty->kind != TY_ARRAY) || n->kind == N_DEREF || (n->kind == N_INDEX && n->ty->kind != TY_ARRAY);
}
static int scalar(Type *t) { return is_integer(t) || is_pointerish(t); }

static void expr(Node *n);
static void check_cond(Node *n, const char *what) {
    expr(n);
    if (n->ty != ty_err && !scalar(n->ty)) error(n->pos, "%s condition has type '%s', which is not a scalar", what, type_str(n->ty));
}

static void binop(Node *n) {
    Type *l = decay(n->lhs->ty), *r = decay(n->rhs->ty);
    if (n->lhs->ty == ty_err || n->rhs->ty == ty_err) { n->ty = ty_err; return; }
    switch (n->op) {
    case T_PLUS:
        if (is_integer(l) && is_integer(r)) { n->ty = ty_int; return; }
        if (l->kind == TY_PTR && is_integer(r)) { n->ty = l; return; }               /* p + i: scaled by the code generator */
        if (is_integer(l) && r->kind == TY_PTR) { n->ty = r; return; }
        break;
    case T_MINUS:
        if (is_integer(l) && is_integer(r)) { n->ty = ty_int; return; }
        if (l->kind == TY_PTR && is_integer(r)) { n->ty = l; return; }
        if (l->kind == TY_PTR && r->kind == TY_PTR && same(l, r)) { n->ty = ty_int; return; }   /* p - q: an element count */
        break;
    case T_STAR: case T_SLASH: case T_PERCENT:
        if (is_integer(l) && is_integer(r)) { n->ty = ty_int; return; }
        break;
    default:                                                                         /* comparisons */
        if ((is_integer(l) && is_integer(r)) || (l->kind == TY_PTR && r->kind == TY_PTR && same(l, r))) { n->ty = ty_int; return; }
        if ((n->op == T_EQ || n->op == T_NE) && ((l->kind == TY_PTR && n->rhs->kind == N_NUM && n->rhs->val == 0) ||
                                                 (r->kind == TY_PTR && n->lhs->kind == N_NUM && n->lhs->val == 0))) { n->ty = ty_int; return; }
    }
    char op[8]; snprintf(op, sizeof op, "%.*s", (int)strlen(tok_name(n->op)) - 2, tok_name(n->op) + 1);
    error(n->pos, "invalid operands to '%s': '%s' and '%s'", op, type_str(n->lhs->ty), type_str(n->rhs->ty));
    n->ty = ty_err;
}

static void expr(Node *n) {
    switch (n->kind) {
    case N_NUM: n->ty = ty_int; return;
    case N_STR: n->ty = array_of(ty_char, n->slen + 1); n->str_id = P->nstrs; PUSH(P->strs, P->nstrs, n); return;
    case N_VAR: {
        Sym *s = lookup(n->name);
        if (!s) { undeclared(n->pos, n->name, 0); n->ty = ty_err; return; }
        if (s->fn) { error(n->pos, "'%s' is a function; Tiny has no function pointers", n->name); n->ty = ty_err; return; }
        n->var = s->var; n->ty = s->var->ty; return;
    }
    case N_BINOP: expr(n->lhs); expr(n->rhs); binop(n); return;
    case N_AND: case N_OR: check_cond(n->lhs, "logical"); check_cond(n->rhs, "logical"); n->ty = ty_int; return;
    case N_NOT: check_cond(n->lhs, "'!'"); n->ty = ty_int; return;
    case N_NEG:
        expr(n->lhs); n->ty = ty_int;
        if (n->lhs->ty != ty_err && !is_integer(n->lhs->ty)) { error(n->pos, "cannot negate a value of type '%s'", type_str(n->lhs->ty)); n->ty = ty_err; }
        return;
    case N_ADDR:
        expr(n->lhs);
        if (n->lhs->ty == ty_err) { n->ty = ty_err; return; }
        if (n->lhs->kind != N_VAR && n->lhs->kind != N_DEREF && n->lhs->kind != N_INDEX) {
            error(n->pos, "cannot take the address of this expression"); n->ty = ty_err; return;
        }
        n->ty = ptr_to(n->lhs->ty->kind == TY_ARRAY ? n->lhs->ty->base : n->lhs->ty); return;   /* &a == &a[0] in Tiny */
    case N_DEREF:
        expr(n->lhs);
        if (n->lhs->ty == ty_err) { n->ty = ty_err; return; }
        if (!is_pointerish(n->lhs->ty)) { error(n->pos, "cannot dereference a value of type '%s'", type_str(n->lhs->ty)); n->ty = ty_err; return; }
        if (n->lhs->ty->base->kind == TY_VOID) { error(n->pos, "cannot dereference 'void*'"); n->ty = ty_err; return; }
        n->ty = n->lhs->ty->base; return;
    case N_INDEX:
        expr(n->lhs); expr(n->rhs);
        if (n->lhs->ty == ty_err || n->rhs->ty == ty_err) { n->ty = ty_err; return; }
        if (!is_pointerish(n->lhs->ty)) { error(n->pos, "subscripted value has type '%s', which is not an array or pointer", type_str(n->lhs->ty)); n->ty = ty_err; return; }
        if (!is_integer(n->rhs->ty)) { error(n->rhs->pos, "array subscript has type '%s', not an integer", type_str(n->rhs->ty)); n->ty = ty_err; return; }
        n->ty = n->lhs->ty->base; return;
    case N_ASSIGN:
        expr(n->lhs); expr(n->rhs); n->ty = n->lhs->ty;
        if (n->lhs->ty == ty_err || n->rhs->ty == ty_err) return;
        if (!is_lvalue(n->lhs)) { error(n->lhs->pos, n->lhs->ty->kind == TY_ARRAY ? "cannot assign to an array" : "expression is not assignable"); return; }
        if (!assignable(n->lhs->ty, n->rhs))
            error(n->pos, "cannot assign a value of type '%s' to a variable of type '%s'", type_str(decay(n->rhs->ty)), type_str(n->lhs->ty));
        return;
    case N_CALL: {
        Sym *s = lookup(n->name);
        for (int i = 0; i < n->nkids; i++) expr(n->kids[i]);
        if (!s) { undeclared(n->pos, n->name, 1); n->ty = ty_err; return; }
        if (!s->fn) { error(n->pos, "called object '%s' is not a function", n->name); n->ty = ty_err; return; }
        Func *f = s->fn; n->fn = f; n->ty = f->ty->ret;
        if (n->nkids != f->nparams) {
            error(n->pos, "too %s arguments to '%s': expected %d, have %d", n->nkids < f->nparams ? "few" : "many", f->name, f->nparams, n->nkids);
            note(f->pos, "'%s' declared here", f->name); return;
        }
        if (n->nkids > 6) error(n->pos, "Tiny passes at most 6 arguments, in registers");
        for (int i = 0; i < n->nkids; i++)
            if (!assignable(f->params[i]->ty, n->kids[i])) {
                error(n->kids[i]->pos, "argument %d of '%s' has type '%s', but the parameter '%s' is '%s'",
                      i + 1, f->name, type_str(decay(n->kids[i]->ty)), f->params[i]->name, type_str(f->params[i]->ty));
                note(f->params[i]->pos, "parameter declared here");
            }
        return;
    }
    default: fprintf(stderr, "internal error: expr kind %d\n", n->kind); exit(2);
    }
}

static int returns(Node *n) {          /* does every path through n end in a return? */
    if (!n) return 0;
    switch (n->kind) {
    case N_RETURN: return 1;
    case N_BLOCK: for (int i = 0; i < n->nkids; i++) if (returns(n->kids[i])) return 1; return 0;
    case N_IF: return returns(n->then) && returns(n->els);
    default: return 0;
    }
}

static void stmt(Node *n) {
    switch (n->kind) {
    case N_BLOCK:
        depth++; { int mark = nsyms; for (int i = 0; i < n->nkids; i++) stmt(n->kids[i]); nsyms = mark; } depth--; return;
    case N_DECL: {
        if (n->decl_ty->kind == TY_VOID) error(n->pos, "variable '%s' declared void", n->name);
        Var *v = calloc(1, sizeof *v); v->name = n->name; v->ty = n->decl_ty; v->pos = n->pos;
        v->id = cur->nlocals; PUSH(cur->locals, cur->nlocals, v); n->var = v;
        if (n->init) {
            expr(n->init);                                       /* the initializer cannot see the new name */
            if (n->decl_ty->kind == TY_ARRAY) error(n->init->pos, "Tiny cannot initialise an array in its declaration");
            else if (!assignable(n->decl_ty, n->init))
                error(n->init->pos, "initialising '%s' with a value of type '%s'", type_str(n->decl_ty), type_str(decay(n->init->ty)));
        }
        declare(n->name, v, NULL, n->pos); return;
    }
    case N_IF: check_cond(n->cond, "'if'"); stmt(n->then); if (n->els) stmt(n->els); return;
    case N_WHILE: check_cond(n->cond, "'while'"); stmt(n->body); return;
    case N_FOR:
        if (n->init) expr(n->init);
        if (n->cond) check_cond(n->cond, "'for'");
        if (n->step) expr(n->step);
        stmt(n->body); return;
    case N_RETURN: {
        Type *rt = cur->ty->ret;
        if (!n->lhs) { if (rt->kind != TY_VOID) error(n->pos, "non-void function '%s' should return a value", cur->name); return; }
        expr(n->lhs);
        if (rt->kind == TY_VOID) error(n->lhs->pos, "void function '%s' should not return a value", cur->name);
        else if (!assignable(rt, n->lhs))
            error(n->lhs->pos, "returning '%s' from function '%s' declared to return '%s'", type_str(decay(n->lhs->ty)), cur->name, type_str(rt));
        return;
    }
    case N_EXPR: expr(n->lhs); return;
    default: expr(n); return;
    }
}

int check_program(Program *p) {
    P = p; nerrors = 0; nsyms = 0; depth = 0;
    for (int i = 0; i < p->nglobals; i++) declare(p->globals[i]->name, p->globals[i], NULL, p->globals[i]->pos);
    for (int i = 0; i < p->nfuncs; i++) {
        Func *f = p->funcs[i]; Sym *prev = lookup(f->name);
        if (prev && prev->fn && !(prev->fn->body && f->body)) {              /* a declaration and a definition */
            if (!same(prev->fn->ty->ret, f->ty->ret) || prev->fn->nparams != f->nparams) {
                error(f->pos, "conflicting types for '%s'", f->name); note(prev->fn->pos, "previous declaration is here");
            }
            if (f->body) prev->fn = f;
            continue;
        }
        declare(f->name, NULL, f, f->pos);
    }
    for (int i = 0; i < p->nfuncs; i++) {
        Func *f = p->funcs[i]; if (!f->body) continue;
        cur = f; depth = 1; int mark = nsyms;
        for (int j = 0; j < f->nparams; j++) {
            Var *v = f->params[j]; v->id = f->nlocals; PUSH(f->locals, f->nlocals, v);
            declare(v->name, v, NULL, v->pos);
        }
        stmt(f->body);
        if (f->ty->ret->kind != TY_VOID && strcmp(f->name, "main") && !returns(f->body))
            error(f->pos, "control can reach the end of non-void function '%s'", f->name);
        nsyms = mark;
    }
    return nerrors;
}
