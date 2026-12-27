/* front.h - the front end shared by every Mini implementation in Chapter 38: lexer, parser and resolver.
   Mini has 64-bit integers, function-scoped variables (like JavaScript's var), top-level functions,
   if/else, while, return and print.  Variables are resolved while parsing: a name inside a function is
   one of its locals (parameters first, then each var in order of appearance) or else a global. */
#ifndef FRONT_H
#define FRONT_H
#include <stdint.h>

typedef enum {
    N_NUM, N_LOCAL, N_GLOBAL, N_SETLOCAL, N_SETGLOBAL, N_BIN, N_NEG, N_NOT, N_AND, N_OR, N_CALL,
    N_BLOCK, N_IF, N_WHILE, N_RETURN, N_PRINT, N_EXPR,
} Kind;

/* binary operators, in the order the bytecode uses them too */
typedef enum { OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD, OP_LT, OP_LE, OP_GT, OP_GE, OP_EQ, OP_NE } BinOp;

typedef struct Node {
    Kind kind; int line;
    BinOp op;                      /* N_BIN */
    int64_t num;                   /* N_NUM */
    int slot;                      /* N_LOCAL/N_SETLOCAL: local slot; N_GLOBAL/N_SETGLOBAL: global index; N_CALL: function index */
    const char *name;              /* the variable or function name, kept for error messages and Lab 1's --names mode */
    struct Node *a, *b, *c;        /* operands; N_IF: cond, then, else; N_WHILE: cond, body */
    struct Node **kids; int nkids; /* N_BLOCK statements, N_CALL arguments */
} Node;

typedef struct Func {
    const char *name;
    int nparams, nlocals;          /* nlocals includes the parameters */
    const char **localnames;
    Node *body;
} Func;

typedef struct Program {
    Func **funcs; int nfuncs;      /* funcs[0] is the top-level code, called "<main>" */
    const char **globals; int nglobals;
} Program;

Program *parse_program(const char *src, const char *filename);
char *read_file(const char *path);
const char *binop_name(BinOp op);
#endif
