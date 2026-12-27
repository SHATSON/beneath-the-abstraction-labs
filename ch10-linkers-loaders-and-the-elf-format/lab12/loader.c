/* loader.c - load and run a static ELF executable without the kernel's execve loader.
 *
 *   usage: ./loader program [args...]
 *
 * Handles static non-PIE executables (ET_EXEC, fixed addresses) and static PIE (ET_DYN,
 * loaded at an address we choose). Dynamically linked programs need ld.so: refused. */
#include <elf.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/mman.h>
#include <unistd.h>

#define PAGE 4096UL
#define DOWN(x) ((x) & ~(PAGE - 1))
#define UP(x)   DOWN((x) + PAGE - 1)

static void die(const char *msg) { fprintf(stderr, "loader: %s\n", msg); exit(1); }

static int prot_of(uint32_t f)
{
    return (f & PF_R ? PROT_READ : 0) | (f & PF_W ? PROT_WRITE : 0) | (f & PF_X ? PROT_EXEC : 0);
}

/* Switch to the new stack and jump to the entry point. Never returns.
 * The x86-64 ABI says: rsp -> argc, and rdx holds a function for atexit (0 = none). */
__attribute__((noreturn)) static void jump(void *entry, void *sp)
{
    __asm__ volatile("mov %0, %%rsp\n\t"
                     "xor %%edx, %%edx\n\t"
                     "jmp *%1\n\t" : : "r"(sp), "r"(entry) : "memory");
    __builtin_unreachable();
}

int main(int argc, char **argv, char **envp)
{
    if (argc < 2) die("usage: loader program [args...]");
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) die("cannot open program");

    /* 1. Read and check the ELF header and the program headers. */
    Elf64_Ehdr eh;
    if (pread(fd, &eh, sizeof eh, 0) != sizeof eh || memcmp(eh.e_ident, ELFMAG, SELFMAG) ||
        eh.e_ident[EI_CLASS] != ELFCLASS64 || eh.e_machine != EM_X86_64)
        die("not an x86-64 ELF file");
    if (eh.e_type != ET_EXEC && eh.e_type != ET_DYN) die("not an executable");
    Elf64_Phdr ph[64];
    if (eh.e_phnum > 64 || pread(fd, ph, eh.e_phnum * sizeof *ph, eh.e_phoff) != (ssize_t)(eh.e_phnum * sizeof *ph))
        die("bad program headers");

    /* 2. Find the address range spanned by the PT_LOAD segments. */
    uint64_t lo = UINT64_MAX, hi = 0, phdr_vaddr = 0;
    for (int i = 0; i < eh.e_phnum; i++) {
        if (ph[i].p_type == PT_INTERP) die("dynamically linked program: needs ld.so");
        if (ph[i].p_type != PT_LOAD) continue;
        if (ph[i].p_vaddr < lo) lo = ph[i].p_vaddr;
        if (ph[i].p_vaddr + ph[i].p_memsz > hi) hi = ph[i].p_vaddr + ph[i].p_memsz;
        if (eh.e_phoff >= ph[i].p_offset && eh.e_phoff < ph[i].p_offset + ph[i].p_filesz)
            phdr_vaddr = ph[i].p_vaddr + (eh.e_phoff - ph[i].p_offset);
    }
    lo = DOWN(lo); hi = UP(hi);

    /* 3. Reserve the whole range: at the fixed address for ET_EXEC, anywhere for PIE. */
    int fixed = eh.e_type == ET_EXEC;
    char *base = mmap(fixed ? (void *)lo : NULL, hi - lo, PROT_NONE,
                      MAP_PRIVATE | MAP_ANONYMOUS | (fixed ? MAP_FIXED_NOREPLACE : 0), -1, 0);
    if (base == MAP_FAILED) die("cannot reserve address range");
    uint64_t bias = (uint64_t)base - lo;            /* 0 for ET_EXEC */

    /* 4. Map each segment: copy file bytes, leave the rest (.bss) zero, set protections. */
    for (int i = 0; i < eh.e_phnum; i++) {
        if (ph[i].p_type != PT_LOAD) continue;
        char *seg = (char *)(ph[i].p_vaddr + bias);
        char *page = (char *)DOWN((uint64_t)seg);
        size_t len = UP((uint64_t)seg + ph[i].p_memsz) - (uint64_t)page;
        if (mmap(page, len, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == MAP_FAILED)
            die("mmap segment");
        if (pread(fd, seg, ph[i].p_filesz, ph[i].p_offset) != (ssize_t)ph[i].p_filesz) die("read segment");
        mprotect(page, len, prot_of(ph[i].p_flags));
    }
    close(fd);

    /* 5. Build the initial stack exactly as the kernel would:
     *    argc | argv[0..] | NULL | envp[0..] | NULL | auxv pairs | AT_NULL               */
    size_t stack_size = 8 << 20;
    char *stack = mmap(NULL, stack_size, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS | MAP_GROWSDOWN, -1, 0);
    if (stack == MAP_FAILED) die("mmap stack");
    uint64_t *sp = (uint64_t *)(stack + stack_size);
    static unsigned char random_bytes[16];          /* AT_RANDOM: seeds the stack canary */
    for (int i = 0; i < 16; i++) random_bytes[i] = (unsigned char)rand();
    int envc = 0;
    while (envp[envc]) envc++;
    uint64_t auxv[][2] = {
        {AT_PHDR, phdr_vaddr + bias}, {AT_PHENT, sizeof(Elf64_Phdr)}, {AT_PHNUM, eh.e_phnum},
        {AT_PAGESZ, PAGE}, {AT_ENTRY, eh.e_entry + bias}, {AT_RANDOM, (uint64_t)random_bytes},
        {AT_HWCAP, getauxval(AT_HWCAP)}, {AT_HWCAP2, getauxval(AT_HWCAP2)},
        {AT_SYSINFO_EHDR, getauxval(AT_SYSINFO_EHDR)},    /* share our vDSO */
        {AT_UID, getuid()}, {AT_EUID, geteuid()}, {AT_GID, getgid()}, {AT_EGID, getegid()},
        {AT_SECURE, 0}, {AT_EXECFN, (uint64_t)argv[1]}, {AT_NULL, 0}};
    size_t words = 1 + (argc - 1) + 1 + envc + 1 + 2 * (sizeof auxv / sizeof auxv[0]);
    sp -= words;
    sp = (uint64_t *)((uint64_t)sp & ~15UL);        /* rsp must be 16-byte aligned at entry */
    uint64_t *p = sp;
    *p++ = argc - 1;                                /* the program's argc: drop "loader" */
    for (int i = 1; i < argc; i++) *p++ = (uint64_t)argv[i];
    *p++ = 0;
    for (int i = 0; i < envc; i++) *p++ = (uint64_t)envp[i];
    *p++ = 0;
    memcpy(p, auxv, sizeof auxv);

    fprintf(stderr, "loader: %s %s, %d segments at bias %#lx, entry %#lx\n",
            argv[1], fixed ? "ET_EXEC" : "ET_DYN (PIE)", eh.e_phnum, (unsigned long)bias,
            (unsigned long)(eh.e_entry + bias));
    jump((void *)(eh.e_entry + bias), sp);
}
