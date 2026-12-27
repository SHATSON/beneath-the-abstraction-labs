/* ir.h - a three-address intermediate representation: functions made of basic blocks, blocks made of
   instructions on an unlimited supply of virtual registers (%0, %1, ...).  Every block ends in exactly
   one terminator (jmp, br or ret).  Lab 7 adds phi instructions and puts the IR in SSA form. */
#ifndef IR_H
#define IR_H
#include <stdio.h>
#include "sema.h"

typedef enum {
    I_CONST,                         /* dst = imm */
    I_COPY,                          /* dst = a */
    I_ADD, I_SUB, I_MUL, I_DIV, I_MOD, I_EQ, I_NE, I_LT, I_LE, I_GT, I_GE,   /* dst = a op b */
    I_NEG, I_NOT, I_SEXT8,           /* dst = op a  (sext8: keep the low byte, sign-extended: char) */
    I_SLOT,                          /* dst = address of the stack slot at offset imm */
    I_GLOBAL,                        /* dst = address of global sym */
    I_STR,                           /* dst = address of string literal number imm */
    I_LOAD,                          /* dst = *(size bytes at a), sign-extended */
    I_STORE,                         /* *(size bytes at a) = b */
    I_CALL,                          /* dst = sym(args...)  (dst = -1 for a void call) */
    I_PHI,                           /* dst = phi [pred_1: v_1], [pred_2: v_2], ...   (Lab 7) */
    I_JMP, I_BR, I_RET,              /* terminators: jmp t;  br a, t, f;  ret a (a = -1: no value) */
} Op;

typedef struct Block Block;
typedef struct Inst {
    Op op;
    int dst, a, b;                   /* virtual registers; -1 when unused */
    int64_t imm; int size;           /* constants, slot offsets, string numbers; load/store width */
    char *sym;                       /* call target or global name */
    int *args; int nargs;            /* call arguments; phi incoming values */
    Block **phiblk;                  /* phi: the predecessor each incoming value comes from */
    Block *t, *f;                    /* branch targets */
} Inst;

struct Block {
    int id;
    Inst **ins; int nins;
    Block **preds; int npreds;
    Block **succs; int nsuccs;
    /* filled in by the SSA construction in Lab 7 */
    Block *idom; Block **df; int ndf; Block **kids; int nkids; int rpo; int visited;
};

typedef struct {
    char *name; Func *ast;
    int *params; int nparams;        /* the virtual registers that hold the incoming arguments */
    Block **blocks; int nblocks;     /* blocks[0] is the entry */
    int nvregs;
    int frame;                       /* bytes of stack slots (arrays and address-taken variables) */
    char **vname;                    /* vreg -> source variable name, for printing (NULL for temporaries) */
} IFunc;

typedef struct { Program *ast; IFunc **funcs; int nfuncs; } IProgram;

IProgram *lower_program(Program *p);
void print_ifunc(IFunc *f, FILE *out);
void compute_cfg(IFunc *f);          /* fill in preds/succs from the terminators */
int64_t interp_program(IProgram *ip); /* run main() in an IR interpreter, for testing; returns its result */
int is_terminator(Op op);
#endif
