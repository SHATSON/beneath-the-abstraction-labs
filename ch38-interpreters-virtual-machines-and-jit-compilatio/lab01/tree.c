/* tree.c - Lab 1: a tree-walking interpreter for Mini.
       tree [--names] [--count] prog.mini
   eval() walks the syntax tree recursively: each node evaluates its children and combines the results.
   By default a variable is found by the slot the resolver gave it.  --names finds it the way a naive
   interpreter does, by comparing its name against every variable in scope.  --count reports the number
   of nodes evaluated. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "front.h"

static Program *P;
static int64_t *globals;
static int by_name;
static long long nodes;                       /* nodes evaluated, for --count */

typedef struct Frame { Func *fn; int64_t *locals; } Frame;

static int returning; static int64_t retval;  /* set by return, checked by blocks and loops */

static void runtime_error(Node *n, const char *msg) { fflush(stdout); fprintf(stderr, "line %d: runtime error: %s\n", n->line, msg); exit(1); }

/* --names: search the current function's locals, then the globals, by name */
static int64_t *lookup(Frame *f, const char *name) {
    for (int i = 0; i < f->fn->nlocals; i++) if (!strcmp(f->fn->localnames[i], name)) return &f->locals[i];
    for (int i = 0; i < P->nglobals; i++) if (!strcmp(P->globals[i], name)) return &globals[i];
    return NULL;                              /* the resolver already rejected undefined names */
}
static int64_t *var(Frame *f, Node *n, int local) {
    if (by_name) return lookup(f, n->name);
    return local ? &f->locals[n->slot] : &globals[n->slot];
}

static int64_t call(Func *fn, int64_t *args);

static int64_t eval(Frame *f, Node *n) {
    nodes++;
    switch (n->kind) {
    case N_NUM: return n->num;
    case N_LOCAL: return *var(f, n, 1);
    case N_GLOBAL: return *var(f, n, 0);
    case N_SETLOCAL: { int64_t v = eval(f, n->a); *var(f, n, 1) = v; return v; }
    case N_SETGLOBAL: { int64_t v = eval(f, n->a); *var(f, n, 0) = v; return v; }
    case N_NEG: return -eval(f, n->a);
    case N_NOT: return !eval(f, n->a);
    case N_AND: return eval(f, n->a) ? eval(f, n->b) != 0 : 0;
    case N_OR: return eval(f, n->a) ? 1 : eval(f, n->b) != 0;
    case N_BIN: {
        int64_t a = eval(f, n->a), b = eval(f, n->b);
        switch (n->op) {
        case OP_ADD: return a + b;  case OP_SUB: return a - b;  case OP_MUL: return a * b;
        case OP_DIV: if (b == 0) runtime_error(n, "division by zero"); return a / b;
        case OP_MOD: if (b == 0) runtime_error(n, "division by zero"); return a % b;
        case OP_LT: return a < b;   case OP_LE: return a <= b;  case OP_GT: return a > b;
        case OP_GE: return a >= b;  case OP_EQ: return a == b;  case OP_NE: return a != b;
        }
        return 0;
    }
    case N_CALL: {
        int64_t args[16];
        for (int i = 0; i < n->nkids; i++) args[i] = eval(f, n->kids[i]);
        return call(P->funcs[n->slot], args);
    }
    case N_BLOCK:
        for (int i = 0; i < n->nkids && !returning; i++) eval(f, n->kids[i]);
        return 0;
    case N_IF:
        if (eval(f, n->a)) eval(f, n->b); else if (n->c) eval(f, n->c);
        return 0;
    case N_WHILE:
        while (!returning && eval(f, n->a)) eval(f, n->b);
        return 0;
    case N_RETURN: retval = eval(f, n->a); returning = 1; return 0;
    case N_PRINT: printf("%lld\n", (long long)eval(f, n->a)); return 0;
    case N_EXPR: eval(f, n->a); return 0;
    }
    return 0;
}

static int depth;
static int64_t call(Func *fn, int64_t *args) {
    if (++depth > 10000) { fprintf(stderr, "runtime error: stack overflow in %s\n", fn->name); exit(1); }
    int64_t locals[fn->nlocals + 1];           /* parameters first, then the function's other variables */
    memset(locals, 0, sizeof locals);
    for (int i = 0; i < fn->nparams; i++) locals[i] = args[i];
    Frame f = {fn, locals};
    eval(&f, fn->body);
    int64_t r = returning ? retval : 0;
    returning = 0; depth--;
    return r;
}

int main(int argc, char **argv) {
    const char *path = NULL; int count = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--names")) by_name = 1;
        else if (!strcmp(argv[i], "--count")) count = 1;
        else path = argv[i];
    }
    if (!path) { fprintf(stderr, "usage: tree [--names] [--count] prog.mini\n"); return 2; }
    P = parse_program(read_file(path), path);
    globals = calloc(P->nglobals + 1, sizeof *globals);
    call(P->funcs[0], NULL);
    if (count) fprintf(stderr, "nodes evaluated: %lld\n", nodes);
    return 0;
}
