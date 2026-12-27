/* type.c - the type representation shared by every stage. */
#include <stdio.h>
#include <stdlib.h>
#include "ast.h"
static Type t_int = {.kind = TY_INT, .size = 8}, t_char = {.kind = TY_CHAR, .size = 1}, t_void = {.kind = TY_VOID};
Type *ty_int = &t_int, *ty_char = &t_char, *ty_void = &t_void;
Type *ptr_to(Type *base) { Type *t = calloc(1, sizeof *t); t->kind = TY_PTR; t->size = 8; t->base = base; return t; }
Type *array_of(Type *base, int len) { Type *t = calloc(1, sizeof *t); t->kind = TY_ARRAY; t->size = base->size * len; t->base = base; t->len = len; return t; }
int is_integer(Type *t) { return t->kind == TY_INT || t->kind == TY_CHAR; }
int is_pointerish(Type *t) { return t->kind == TY_PTR || t->kind == TY_ARRAY; }
const char *type_str(Type *t) {                    /* a fresh string, for diagnostics */
    char *b = malloc(64);
    switch (t->kind) {
    case TY_INT: return "int"; case TY_CHAR: return "char"; case TY_VOID: return "void";
    case TY_PTR: snprintf(b, 64, "%s*", type_str(t->base)); return b;
    case TY_ARRAY: snprintf(b, 64, "%s[%d]", type_str(t->base), t->len); return b;
    case TY_FUNC: snprintf(b, 64, "%s(...)", type_str(t->ret)); return b;
    }
    return "?";
}
