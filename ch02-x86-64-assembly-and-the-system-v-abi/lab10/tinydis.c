/* tinydis.c - a table-free x86-64 disassembler for a useful subset of
 * instructions, printing Intel syntax in the same style as Capstone.
 * Build: cc -std=c17 -Wall -Wextra -O2 -o tinydis tinydis.c
 * Usage: ./tinydis FILE [START_ADDRESS]   (FILE holds raw machine code)
 */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *reg64[16] = { "rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi",
                                 "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15" };
static const char *reg32[16] = { "eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi",
                                 "r8d", "r9d", "r10d", "r11d", "r12d", "r13d", "r14d", "r15d" };
static const char *grp1[8] = { "add", "or", "adc", "sbb", "and", "sub", "xor", "cmp" };
static const char *cc[16] = { "jo", "jno", "jb", "jae", "je", "jne", "jbe", "ja",
                              "js", "jns", "jp", "jnp", "jl", "jge", "jle", "jg" };

typedef struct {
    const uint8_t *start;     /* first byte of the current instruction */
    const uint8_t *p, *end;   /* cursor into the code */
    uint64_t addr;            /* address of the current instruction */
    int rex_w, rex_r, rex_x, rex_b;
} dec;

/* Branch targets are relative to the address of the NEXT instruction. */
static uint64_t next_addr(dec *d) { return d->addr + (uint64_t)(d->p - d->start); }

static int need(dec *d, int n) { return d->end - d->p >= n; }
static uint8_t  u8(dec *d)  { return *d->p++; }
static int32_t  s32(dec *d) { int32_t v; memcpy(&v, d->p, 4); d->p += 4; return v; }  /* little-endian host */
static int64_t  s64(dec *d) { int64_t v; memcpy(&v, d->p, 8); d->p += 8; return v; }

/* Capstone prints numbers 0..9 in decimal and larger ones in hex. */
static void num(char *out, uint64_t v)
{
    if (v <= 9) sprintf(out, "%" PRIu64, v);
    else        sprintf(out, "0x%" PRIx64, v);
}

/* Decode a ModRM byte (plus SIB and displacement) into "reg" and "rm"
 * strings. size_kw is the "qword ptr" style prefix for memory operands,
 * or NULL for lea. Returns 0 if the bytes run out. */
static int modrm(dec *d, int is64, const char *size_kw, int *reg_field, char *rm_out)
{
    if (!need(d, 1)) return 0;
    uint8_t m = u8(d);
    int mod = m >> 6, reg = (m >> 3) & 7, rm = m & 7;
    *reg_field = reg | (d->rex_r << 3);

    if (mod == 3) {                                       /* register operand */
        int r = rm | (d->rex_b << 3);
        strcpy(rm_out, is64 ? reg64[r] : reg32[r]);
        return 1;
    }

    char base[8] = "", index[16] = "";
    int64_t disp = 0;
    int rip = 0;
    if (rm == 4) {                                        /* SIB byte follows */
        if (!need(d, 1)) return 0;
        uint8_t sib = u8(d);
        int scale = 1 << (sib >> 6);
        int idx = ((sib >> 3) & 7) | (d->rex_x << 3);
        int b = sib & 7;
        if (idx != 4) {                                   /* index 100 = none */
            if (scale == 1) sprintf(index, "%s", reg64[idx]);
            else            sprintf(index, "%s*%d", reg64[idx], scale);
        }
        if (b == 5 && mod == 0) {                         /* no base, disp32 */
            if (!need(d, 4)) return 0;
            disp = s32(d);
        } else {
            strcpy(base, reg64[b | (d->rex_b << 3)]);
        }
    } else if (rm == 5 && mod == 0) {                     /* RIP-relative */
        if (!need(d, 4)) return 0;
        disp = s32(d);
        rip = 1;
    } else {
        strcpy(base, reg64[rm | (d->rex_b << 3)]);
    }
    if (mod == 1) { if (!need(d, 1)) return 0; disp = (int8_t)u8(d); }
    if (mod == 2) { if (!need(d, 4)) return 0; disp = s32(d); }

    char *o = rm_out;
    if (size_kw) o += sprintf(o, "%s ptr ", size_kw);
    o += sprintf(o, "[");
    if (rip)        o += sprintf(o, "rip");
    if (base[0])    o += sprintf(o, "%s", base);
    if (index[0])   o += sprintf(o, "%s%s", (base[0] || rip) ? " + " : "", index);
    if (disp != 0 || (!base[0] && !index[0] && !rip)) {
        char n[32];
        int has_reg = base[0] || index[0] || rip;
        num(n, (uint64_t)(disp < 0 ? -disp : disp));
        if (has_reg) o += sprintf(o, " %c %s", disp < 0 ? '-' : '+', n);
        else         o += sprintf(o, "%s", n);
    }
    sprintf(o, "]");
    return 1;
}

/* Decode one instruction into text. Returns 0 if unsupported or truncated. */
static int decode_one(dec *d, char *text)
{
    d->rex_w = d->rex_r = d->rex_x = d->rex_b = 0;
    if (!need(d, 1)) return 0;
    uint8_t op = u8(d);
    if (op >= 0x40 && op <= 0x4F) {                       /* REX prefix: 0100WRXB */
        d->rex_w = (op >> 3) & 1; d->rex_r = (op >> 2) & 1;
        d->rex_x = (op >> 1) & 1; d->rex_b = op & 1;
        if (!need(d, 1)) return 0;
        op = u8(d);
    }
    int w = d->rex_w, reg;
    const char **R = w ? reg64 : reg32;
    const char *sz = w ? "qword" : "dword";
    char rm[64], n[32];

    switch (op) {
    case 0x01: case 0x29: case 0x31: case 0x39: case 0x85: case 0x89: {   /* op r/m, r */
        const char *mn = op == 0x01 ? "add" : op == 0x29 ? "sub" : op == 0x31 ? "xor"
                       : op == 0x39 ? "cmp" : op == 0x85 ? "test" : "mov";
        if (!modrm(d, w, sz, &reg, rm)) return 0;
        sprintf(text, "%s %s, %s", mn, rm, R[reg]);
        return 1;
    }
    case 0x03: case 0x2B: case 0x8B: {                    /* op r, r/m */
        const char *mn = op == 0x03 ? "add" : op == 0x2B ? "sub" : "mov";
        if (!modrm(d, w, sz, &reg, rm)) return 0;
        sprintf(text, "%s %s, %s", mn, R[reg], rm);
        return 1;
    }
    case 0x8D:                                            /* lea r, m */
        if (!modrm(d, w, NULL, &reg, rm)) return 0;
        sprintf(text, "lea %s, %s", R[reg], rm);
        return 1;
    case 0x83: case 0x81: {                               /* group 1: op r/m, imm */
        if (!modrm(d, w, sz, &reg, rm)) return 0;
        int64_t imm;
        if (op == 0x83) { if (!need(d, 1)) return 0; imm = (int8_t)u8(d); }
        else            { if (!need(d, 4)) return 0; imm = s32(d); }
        uint64_t shown = w ? (uint64_t)imm : (uint32_t)imm;   /* sign-extended to operand size */
        num(n, shown);
        sprintf(text, "%s %s, %s", grp1[reg & 7], rm, n);
        return 1;
    }
    case 0xC7:                                            /* mov r/m, imm32 */
        if (!modrm(d, w, sz, &reg, rm) || (reg & 7) != 0 || !need(d, 4)) return 0;
        { int64_t imm = s32(d); num(n, w ? (uint64_t)imm : (uint32_t)imm); }
        sprintf(text, "mov %s, %s", rm, n);
        return 1;
    case 0xFF:                                            /* call/jmp r/m64 */
        if (!modrm(d, 1, "qword", &reg, rm)) return 0;
        if ((reg & 7) == 2) { sprintf(text, "call %s", rm); return 1; }
        if ((reg & 7) == 4) { sprintf(text, "jmp %s", rm); return 1; }
        return 0;
    case 0x05: case 0x0D: case 0x25: case 0x2D: case 0x35: case 0x3D: {
        /* short forms: op eax/rax, imm32 (bits 3-5 of the opcode pick the operation) */
        if (!need(d, 4)) return 0;
        int64_t imm = s32(d);
        num(n, w ? (uint64_t)imm : (uint32_t)imm);
        sprintf(text, "%s %s, %s", grp1[(op >> 3) & 7], R[0], n);
        return 1;
    }
    case 0xC3: strcpy(text, "ret");   return 1;
    case 0x90: strcpy(text, "nop");   return 1;
    case 0xCC: strcpy(text, "int3");  return 1;
    case 0xC9: strcpy(text, "leave"); return 1;
    case 0xE8: case 0xE9: {                               /* call/jmp rel32 */
        if (!need(d, 4)) return 0;
        int64_t rel = s32(d);
        num(n, next_addr(d) + (uint64_t)rel);
        sprintf(text, "%s %s", op == 0xE8 ? "call" : "jmp", n);
        return 1;
    }
    case 0xEB: {                                          /* jmp rel8 */
        if (!need(d, 1)) return 0;
        int64_t rel = (int8_t)u8(d);
        num(n, next_addr(d) + (uint64_t)rel);
        sprintf(text, "jmp %s", n);
        return 1;
    }
    case 0x0F: {                                          /* two-byte opcodes */
        if (!need(d, 1)) return 0;
        uint8_t op2 = u8(d);
        if (op2 == 0x05) { strcpy(text, "syscall"); return 1; }
        if (op2 >= 0x80 && op2 <= 0x8F) {                 /* jcc rel32 */
            if (!need(d, 4)) return 0;
            int64_t rel = s32(d);
            num(n, next_addr(d) + (uint64_t)rel);
            sprintf(text, "%s %s", cc[op2 & 15], n);
            return 1;
        }
        return 0;
    }
    default:
        if (op >= 0x50 && op <= 0x57) { sprintf(text, "push %s", reg64[(op & 7) | (d->rex_b << 3)]); return 1; }
        if (op >= 0x58 && op <= 0x5F) { sprintf(text, "pop %s",  reg64[(op & 7) | (d->rex_b << 3)]); return 1; }
        if (op >= 0x70 && op <= 0x7F) {                   /* jcc rel8 */
            if (!need(d, 1)) return 0;
            int64_t rel = (int8_t)u8(d);
            num(n, next_addr(d) + (uint64_t)rel);
            sprintf(text, "%s %s", cc[op & 15], n);
            return 1;
        }
        if (op >= 0xB8 && op <= 0xBF) {                   /* mov r, imm32 / imm64 */
            int r = (op & 7) | (d->rex_b << 3);
            if (w) { if (!need(d, 8)) return 0; num(n, (uint64_t)s64(d)); sprintf(text, "movabs %s, %s", reg64[r], n); }
            else   { if (!need(d, 4)) return 0; num(n, (uint32_t)s32(d)); sprintf(text, "mov %s, %s", reg32[r], n); }
            return 1;
        }
        return 0;
    }
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s FILE [START_ADDRESS]\n", argv[0]); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }
    static uint8_t code[1 << 20];
    size_t len = fread(code, 1, sizeof code, f);
    fclose(f);
    uint64_t base = argc > 2 ? strtoull(argv[2], NULL, 0) : 0x1000;

    dec d = { code, code, code + len, base, 0, 0, 0, 0 };
    while (d.p < d.end) {
        d.start = d.p;
        d.addr = base + (uint64_t)(d.start - code);
        char text[128];
        if (!decode_one(&d, text)) {                      /* unsupported: skip one byte */
            d.p = d.start + 1;
            strcpy(text, "(unknown)");
        }
        char hex[64] = "", *h = hex;
        for (const uint8_t *q = d.start; q < d.p && h < hex + 45; q++)
            h += sprintf(h, "%02x ", *q);
        printf("%" PRIx64 ":  %-24s %s\n", d.addr, hex, text);
    }
    return 0;
}
