/* regalloc.h - out-of-SSA translation, liveness, and linear-scan register allocation, shared by the
   x86-64 (Lab 8) and RISC-V (Lab 9) back ends.  A target describes its allocatable registers as two
   pools: caller-saved ones, which a call destroys, and callee-saved ones, which survive calls but must be
   saved and restored by any function that uses them. */
#ifndef REGALLOC_H
#define REGALLOC_H
#include "ir.h"

typedef struct { int ncaller, ncallee; } Target;   /* register numbers: 0..ncaller-1, then ncallee more */

typedef struct {
    int *reg;             /* vreg -> register number, or -1 if spilled (or a constant, or unused) */
    int *spill;           /* vreg -> spill slot index, for spilled vregs */
    int nspill;
    char *is_const;       /* vreg defined by a constant: never allocated, rematerialised at each use */
    int64_t *cval;
    int *uses;            /* number of uses of each vreg */
    char *callee_used;    /* which callee-saved registers the function uses (index from 0) */
    int nintervals, nspilled;
} Alloc;

void out_of_ssa(IFunc *f);
Alloc *linear_scan(IFunc *f, Target *t, FILE *log);
#endif
