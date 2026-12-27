/* bcio.c - Lab 2: disassemble, write and read Mini stack bytecode.
   File format (.mbc), all integers 32-bit little-endian:
     "MBC1" nglobals nfuncs, then per function: namelen name nparams nlocals len code[len] */
#include <stdlib.h>
#include <string.h>
#include "bc.h"

const char *bc_name[BC_NOPS] = {
#define X(name, n) #name,
    OPCODES(X)
#undef X
};
const int bc_has_arg[BC_NOPS] = {
#define X(name, n) n,
    OPCODES(X)
#undef X
};

void bc_disassemble(BcProgram *bp, FILE *out) {
    for (int i = 0; i < bp->nfuncs; i++) {
        BcFunc *f = &bp->funcs[i];
        fprintf(out, "function %d %s: %d params, %d locals, %d bytes\n", i, f->name, f->nparams, f->nlocals, f->len);
        for (int pc = 0; pc < f->len;) {
            int op = f->code[pc];
            fprintf(out, "  %4d  line %-3d %-7s", pc, f->lines ? f->lines[pc] : 0, bc_name[op]);
            if (bc_has_arg[op]) {
                int32_t x = bc_arg(f->code + pc + 1);
                if (op == BC_CALL) fprintf(out, " %d (%s)", x, bp->funcs[x].name);
                else fprintf(out, " %d", x);
            }
            fputc('\n', out);
            pc += 1 + 4 * bc_has_arg[op];
        }
    }
}

static void w32(FILE *f, int32_t x) { fwrite(&x, 4, 1, f); }
static int32_t r32(FILE *f) { int32_t x; if (fread(&x, 4, 1, f) != 1) { fprintf(stderr, "truncated bytecode file\n"); exit(1); } return x; }

void bc_write(BcProgram *bp, const char *path) {
    FILE *f = fopen(path, "wb"); if (!f) { perror(path); exit(1); }
    fwrite("MBC1", 1, 4, f); w32(f, bp->nglobals); w32(f, bp->nfuncs);
    for (int i = 0; i < bp->nfuncs; i++) {
        BcFunc *fn = &bp->funcs[i]; int n = strlen(fn->name);
        w32(f, n); fwrite(fn->name, 1, n, f);
        w32(f, fn->nparams); w32(f, fn->nlocals); w32(f, fn->len); fwrite(fn->code, 1, fn->len, f);
    }
    fclose(f);
}

BcProgram *bc_read(const char *path) {
    FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    char magic[4];
    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, "MBC1", 4)) { fprintf(stderr, "%s: not a Mini bytecode file\n", path); exit(1); }
    BcProgram *bp = calloc(1, sizeof *bp);
    bp->nglobals = r32(f); bp->nfuncs = r32(f);
    bp->funcs = calloc(bp->nfuncs, sizeof *bp->funcs);
    for (int i = 0; i < bp->nfuncs; i++) {
        BcFunc *fn = &bp->funcs[i]; int n = r32(f);
        fn->name = calloc(n + 1, 1); if (fread(fn->name, 1, n, f) != (size_t)n) exit(1);
        fn->nparams = r32(f); fn->nlocals = r32(f); fn->len = r32(f);
        fn->code = malloc(fn->len); if (fread(fn->code, 1, fn->len, f) != (size_t)fn->len) exit(1);
    }
    fclose(f);
    return bp;
}
