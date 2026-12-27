/* rv32sim.c - an RV32I instruction-set simulator with just enough
 * machine mode (CSRs, traps, mret) to run the official riscv-tests.
 * Build: cc -std=c17 -Wall -Wextra -O2 -o rv32sim rv32sim.c
 * Usage: ./rv32sim [-t] program.elf      (-t prints a trace of every instruction)
 * Exit status: 0 if the program wrote 1 to "tohost" (pass), 1 otherwise.
 */
#include <elf.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MEM_BASE 0x80000000u
#define MEM_SIZE (1u << 20)                 /* 1 MiB of RAM at 0x80000000 */

static uint8_t  mem[MEM_SIZE];
static uint32_t x[32], pc;                  /* registers; x[0] is forced to 0 */
static uint32_t csr[4096];
static uint32_t tohost_addr;
static int      trace;

enum { CSR_MSTATUS = 0x300, CSR_MISA = 0x301, CSR_MTVEC = 0x305, CSR_MEPC = 0x341,
       CSR_MCAUSE = 0x342, CSR_MTVAL = 0x343, CSR_MHARTID = 0xF14 };

/* ---------- memory: little-endian, byte by byte, so misaligned access works ---------- */
static int in_ram(uint32_t a, uint32_t n) { return a >= MEM_BASE && a - MEM_BASE + n <= MEM_SIZE; }

static int load(uint32_t a, int n, uint32_t *out)
{
    if (!in_ram(a, (uint32_t)n)) return 0;
    uint32_t v = 0;
    for (int i = n - 1; i >= 0; i--) v = (v << 8) | mem[a - MEM_BASE + (uint32_t)i];
    *out = v;
    return 1;
}

static int store(uint32_t a, int n, uint32_t v)
{
    if (!in_ram(a, (uint32_t)n)) return 0;
    for (int i = 0; i < n; i++) mem[a - MEM_BASE + (uint32_t)i] = (uint8_t)(v >> (8 * i));
    return 1;
}

/* ---------- traps ---------- */
static void trap(uint32_t cause, uint32_t tval)
{
    csr[CSR_MEPC] = pc;
    csr[CSR_MCAUSE] = cause;
    csr[CSR_MTVAL] = tval;
    pc = csr[CSR_MTVEC] & ~3u;               /* direct mode only */
}

/* ---------- ELF loading ---------- */
static uint32_t load_elf(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(2); }
    static uint8_t file[4 << 20];
    size_t len = fread(file, 1, sizeof file, f);
    fclose(f);

    Elf32_Ehdr *eh = (Elf32_Ehdr *)file;
    if (len < sizeof *eh || memcmp(eh->e_ident, ELFMAG, SELFMAG) || eh->e_ident[EI_CLASS] != ELFCLASS32
        || eh->e_machine != EM_RISCV) {
        fprintf(stderr, "%s: not a 32-bit RISC-V ELF file\n", path);
        exit(2);
    }
    for (int i = 0; i < eh->e_phnum; i++) {           /* copy every loadable segment */
        Elf32_Phdr *ph = (Elf32_Phdr *)(file + eh->e_phoff + (size_t)i * eh->e_phentsize);
        if (ph->p_type != PT_LOAD) continue;
        if (!in_ram(ph->p_paddr, ph->p_memsz)) { fprintf(stderr, "segment outside RAM\n"); exit(2); }
        memcpy(mem + (ph->p_paddr - MEM_BASE), file + ph->p_offset, ph->p_filesz);
    }
    for (int i = 0; i < eh->e_shnum; i++) {           /* find the "tohost" symbol */
        Elf32_Shdr *sh = (Elf32_Shdr *)(file + eh->e_shoff + (size_t)i * eh->e_shentsize);
        if (sh->sh_type != SHT_SYMTAB) continue;
        Elf32_Shdr *strtab = (Elf32_Shdr *)(file + eh->e_shoff + (size_t)sh->sh_link * eh->e_shentsize);
        for (uint32_t k = 0; k < sh->sh_size / sizeof(Elf32_Sym); k++) {
            Elf32_Sym *s = (Elf32_Sym *)(file + sh->sh_offset) + k;
            if (!strcmp((char *)file + strtab->sh_offset + s->st_name, "tohost")) tohost_addr = s->st_value;
        }
    }
    return eh->e_entry;
}

/* ---------- instruction field helpers ---------- */
static int32_t imm_i(uint32_t i) { return (int32_t)i >> 20; }
static int32_t imm_s(uint32_t i) { return ((int32_t)i >> 25 << 5) | ((i >> 7) & 0x1F); }
static int32_t imm_b(uint32_t i)
{
    return ((int32_t)i >> 31 << 12) | ((i & 0x80) << 4) | ((i >> 20) & 0x7E0) | ((i >> 7) & 0x1E);
}
static int32_t imm_j(uint32_t i)
{
    return ((int32_t)i >> 31 << 20) | (i & 0xFF000) | ((i >> 9) & 0x800) | ((i >> 20) & 0x7FE);
}

/* Execute one instruction. Returns 0 to keep going. */
static int step(void)
{
    uint32_t insn;
    if (pc & 3) { trap(0, pc); return 0; }                 /* misaligned fetch */
    if (!load(pc, 4, &insn)) { trap(1, pc); return 0; }   /* fetch access fault */
    if (trace) fprintf(stderr, "%08" PRIx32 ": %08" PRIx32 "\n", pc, insn);

    uint32_t op = insn & 0x7F, rd = (insn >> 7) & 31, f3 = (insn >> 12) & 7;
    uint32_t rs1 = (insn >> 15) & 31, rs2 = (insn >> 20) & 31, f7 = insn >> 25;
    uint32_t a = x[rs1], b = x[rs2], next = pc + 4, v = 0;
    int write = 1;                                        /* does rd get v? */

    switch (op) {
    case 0x37: v = insn & 0xFFFFF000u; break;                         /* LUI */
    case 0x17: v = pc + (insn & 0xFFFFF000u); break;                  /* AUIPC */
    case 0x6F:                                                        /* JAL */
        v = next; next = pc + (uint32_t)imm_j(insn);
        if (next & 3) { trap(0, next); return 0; }
        break;
    case 0x67:                                                        /* JALR */
        v = next; next = (a + (uint32_t)imm_i(insn)) & ~1u;
        if (next & 3) { trap(0, next); return 0; }
        break;
    case 0x63: {                                                      /* branches */
        int taken;
        switch (f3) {
        case 0: taken = a == b; break;                                /* BEQ */
        case 1: taken = a != b; break;                                /* BNE */
        case 4: taken = (int32_t)a <  (int32_t)b; break;              /* BLT */
        case 5: taken = (int32_t)a >= (int32_t)b; break;              /* BGE */
        case 6: taken = a <  b; break;                                /* BLTU */
        case 7: taken = a >= b; break;                                /* BGEU */
        default: trap(2, insn); return 0;
        }
        if (taken) {
            next = pc + (uint32_t)imm_b(insn);
            if (next & 3) { trap(0, next); return 0; }
        }
        write = 0;
        break;
    }
    case 0x03: {                                                      /* loads */
        uint32_t addr = a + (uint32_t)imm_i(insn), raw;
        int n = (f3 & 3) == 0 ? 1 : (f3 & 3) == 1 ? 2 : 4;
        if (f3 == 3 || f3 > 5) { trap(2, insn); return 0; }
        if (!load(addr, n, &raw)) { trap(5, addr); return 0; }
        if (f3 == 0) v = (uint32_t)(int32_t)(int8_t)raw;              /* LB: sign-extend */
        else if (f3 == 1) v = (uint32_t)(int32_t)(int16_t)raw;        /* LH */
        else v = raw;                                                 /* LW, LBU, LHU */
        break;
    }
    case 0x23: {                                                      /* stores */
        uint32_t addr = a + (uint32_t)imm_s(insn);
        if (f3 > 2) { trap(2, insn); return 0; }
        if (!store(addr, 1 << f3, b)) { trap(7, addr); return 0; }
        if (addr == tohost_addr && b != 0) {                          /* test finished */
            if (b == 1) { printf("PASS\n"); return 1; }
            printf("FAIL (test %" PRIu32 ")\n", b >> 1);
            return 2;
        }
        write = 0;
        break;
    }
    case 0x13: {                                                      /* OP-IMM */
        uint32_t imm = (uint32_t)imm_i(insn), sh = imm & 31;
        switch (f3) {
        case 0: v = a + imm; break;                                   /* ADDI */
        case 2: v = (int32_t)a < (int32_t)imm; break;                 /* SLTI */
        case 3: v = a < imm; break;                                   /* SLTIU */
        case 4: v = a ^ imm; break;                                   /* XORI */
        case 6: v = a | imm; break;                                   /* ORI */
        case 7: v = a & imm; break;                                   /* ANDI */
        case 1: v = a << sh; break;                                   /* SLLI */
        case 5: v = (f7 & 0x20) ? (uint32_t)((int32_t)a >> sh) : a >> sh; break;  /* SRAI / SRLI */
        }
        break;
    }
    case 0x33: {                                                      /* OP */
        uint32_t sh = b & 31;
        switch (f3) {
        case 0: v = (f7 & 0x20) ? a - b : a + b; break;               /* SUB / ADD */
        case 1: v = a << sh; break;                                   /* SLL */
        case 2: v = (int32_t)a < (int32_t)b; break;                   /* SLT */
        case 3: v = a < b; break;                                     /* SLTU */
        case 4: v = a ^ b; break;                                     /* XOR */
        case 5: v = (f7 & 0x20) ? (uint32_t)((int32_t)a >> sh) : a >> sh; break;  /* SRA / SRL */
        case 6: v = a | b; break;                                     /* OR */
        case 7: v = a & b; break;                                     /* AND */
        }
        break;
    }
    case 0x0F: write = 0; break;                                      /* FENCE, FENCE.I: no-ops here */
    case 0x73: {                                                      /* SYSTEM */
        uint32_t c = insn >> 20;
        if (f3 == 0) {
            write = 0;
            if (insn == 0x00000073) { trap(11, 0); return 0; }        /* ECALL from M-mode */
            if (insn == 0x00100073) { trap(3, pc); return 0; }        /* EBREAK */
            if (insn == 0x30200073) { next = csr[CSR_MEPC]; break; }  /* MRET */
            if (insn == 0x10500073) break;                            /* WFI: no-op */
            trap(2, insn); return 0;
        }
        uint32_t old = csr[c], src = (f3 & 4) ? rs1 : a;              /* CSRR?I use rs1 as a 5-bit immediate */
        switch (f3 & 3) {
        case 1: csr[c] = src; break;                                  /* CSRRW(I) */
        case 2: if (rs1) csr[c] = old | src; break;                   /* CSRRS(I) */
        case 3: if (rs1) csr[c] = old & ~src; break;                  /* CSRRC(I) */
        default: trap(2, insn); return 0;
        }
        csr[CSR_MHARTID] = 0;                                         /* read-only */
        v = old;
        break;
    }
    default:
        trap(2, insn);                                                /* illegal instruction */
        return 0;
    }
    if (write && rd) x[rd] = v;
    pc = next;
    return 0;
}

int main(int argc, char **argv)
{
    int argi = 1;
    if (argc > 2 && !strcmp(argv[1], "-t")) { trace = 1; argi = 2; }
    if (argi >= argc) { fprintf(stderr, "usage: %s [-t] program.elf\n", argv[0]); return 2; }

    pc = load_elf(argv[argi]);
    csr[CSR_MISA] = (1u << 30) | (1u << ('I' - 'A'));                /* RV32I */
    for (long n = 0; n < 10000000; n++) {
        int r = step();
        if (r) return r == 1 ? 0 : 1;
    }
    printf("TIMEOUT (no write to tohost after 10 million instructions)\n");
    return 1;
}
