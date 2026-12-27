/* bc.h - Lab 2: Mini's stack bytecode.
   An instruction is a one-byte opcode, followed by one 32-bit little-endian operand for the opcodes
   marked "(x)" below.  The VM keeps an operand stack; each function call gets a frame with its locals.
   Jump operands are absolute byte offsets in the function's code. */
#ifndef BC_H
#define BC_H
#include <stdint.h>
#include <stdio.h>

#define OPCODES(X) \
    X(CONST, 1)      /* (x) push x                                   */ \
    X(LOADL, 1)      /* (x) push local slot x                        */ \
    X(STOREL, 1)     /* (x) pop into local slot x                    */ \
    X(LOADG, 1)      /* (x) push global x                            */ \
    X(STOREG, 1)     /* (x) pop into global x                        */ \
    X(ADD, 0) X(SUB, 0) X(MUL, 0) X(DIV, 0) X(MOD, 0)  /* pop b, pop a, push a op b */ \
    X(LT, 0) X(LE, 0) X(GT, 0) X(GE, 0) X(EQ, 0) X(NE, 0) \
    X(NEG, 0) X(NOT, 0) \
    X(JUMP, 1)       /* (x) continue at offset x                     */ \
    X(JUMPF, 1)      /* (x) pop; if zero, continue at offset x       */ \
    X(CALL, 1)       /* (x) call function x; its arguments are on the stack; push its result */ \
    X(RET, 0)        /* pop the result and return it                 */ \
    X(PRINT, 0)      /* pop and print                                */ \
    X(POP, 0)        /* discard the top of the stack                 */ \
    X(DUP, 0)        /* push the top of the stack again              */ \
    X(HALT, 0)       /* end of the top-level code                    */

enum {
#define X(name, n) BC_##name,
    OPCODES(X)
#undef X
    BC_NOPS
};

typedef struct BcFunc {
    char *name;
    int nparams, nlocals;
    uint8_t *code; int len;
    int *lines;                    /* source line of each byte, for error messages */
} BcFunc;

typedef struct BcProgram {
    BcFunc *funcs; int nfuncs;     /* funcs[0] is the top-level code */
    int nglobals;
} BcProgram;

extern const char *bc_name[BC_NOPS];
extern const int bc_has_arg[BC_NOPS];

struct Program;
BcProgram *compile_stack(struct Program *p);           /* compile.c */
void bc_disassemble(BcProgram *bp, FILE *out);         /* bcio.c */
void bc_write(BcProgram *bp, const char *path);
BcProgram *bc_read(const char *path);

static inline int32_t bc_arg(const uint8_t *pc) { int32_t x; __builtin_memcpy(&x, pc, 4); return x; }
#endif
