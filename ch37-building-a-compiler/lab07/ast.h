/* ast.h - types, the abstract syntax tree, and the parser's interface. */
#ifndef AST_H
#define AST_H
#include "lex.h"

typedef enum { TY_INT, TY_CHAR, TY_VOID, TY_PTR, TY_ARRAY, TY_FUNC } TypeKind;
typedef struct Type {
    TypeKind kind;
    int size;                        /* bytes: int 8, char 1, pointer 8, array len * base */
    struct Type *base;               /* pointer target or array element */
    int len;                         /* array length */
    struct Type *ret, **params; int nparams;   /* functions */
} Type;
extern Type *ty_int, *ty_char, *ty_void;
Type *ptr_to(Type *base);
Type *array_of(Type *base, int len);
int is_integer(Type *t);
int is_pointerish(Type *t);          /* pointer or array: something you can index */
const char *type_str(Type *t);

typedef enum {
    N_NUM, N_STR, N_VAR, N_BINOP, N_NEG, N_NOT, N_ADDR, N_DEREF, N_ASSIGN, N_CALL, N_INDEX, N_AND, N_OR,
    N_BLOCK, N_IF, N_WHILE, N_FOR, N_RETURN, N_EXPR, N_DECL,
} NodeKind;

typedef struct Var {
    char *name; Type *ty; Pos pos;
    int is_global, is_param;
    int offset;                      /* stack-machine backend: offset from %rbp */
    int id;                          /* IR backend: a unique number per function */
} Var;

typedef struct Node {
    NodeKind kind; Pos pos;
    TokKind op;                      /* N_BINOP: which operator */
    struct Node *lhs, *rhs;          /* operands; N_INDEX: lhs[rhs]; N_ASSIGN: lhs = rhs */
    struct Node *cond, *then, *els, *init, *step, *body;
    struct Node **kids; int nkids;   /* N_BLOCK statements, N_CALL arguments */
    int64_t val;                     /* N_NUM */
    char *name;                      /* N_VAR, N_CALL, N_DECL */
    char *str; int slen; int str_id; /* N_STR */
    Type *decl_ty;                   /* N_DECL: the declared type */
    Type *ty;                        /* every expression, filled in by the type checker */
    Var *var;                        /* N_VAR, N_DECL: resolved by the type checker */
    struct Func *fn;                 /* N_CALL: resolved by the type checker */
} Node;

typedef struct Func {
    char *name; Pos pos; Type *ty;   /* ty->kind == TY_FUNC */
    Var **params; int nparams;
    Node *body;                      /* NULL for an extern declaration */
    Var **locals; int nlocals;       /* every local and parameter, filled in by the type checker */
} Func;

typedef struct {
    const char *file, *src;
    Func **funcs; int nfuncs;
    Var **globals; int nglobals;
    Node **strs; int nstrs;          /* string literals, numbered by the type checker */
} Program;

Program *parse(Lexer *lx);
void dump_program(Program *p);       /* S-expressions, for Lab 2 */
#define PUSH(arr, n, x) do { (arr) = realloc((arr), ((n) + 1) * sizeof *(arr)); (arr)[(n)++] = (x); } while (0)
#endif
