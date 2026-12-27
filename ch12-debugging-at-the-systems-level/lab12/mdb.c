/* mdb.c - a minimal debugger: breakpoints on functions, registers, arguments and a
 * backtrace at each hit, built on ptrace, int3 and the ELF symbol table.
 *
 *   usage: ./mdb program function [function...] [-- args...]
 *   (the program must keep frame pointers: -fno-omit-frame-pointer, or -O0) */
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/ptrace.h>
#include <sys/stat.h>
#include <sys/user.h>
#include <sys/wait.h>
#include <unistd.h>

struct sym { char name[64]; uint64_t addr, size; };
static struct sym syms[4096];
static int nsyms;

/* Read FUNC symbols from the executable's .symtab (file addresses, before relocation). */
static void load_symbols(const char *path)
{
    int fd = open(path, O_RDONLY);
    struct stat st;
    if (fd < 0 || fstat(fd, &st) < 0) { perror(path); exit(1); }
    uint8_t *f = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    Elf64_Ehdr *eh = (Elf64_Ehdr *)f;
    Elf64_Shdr *sh = (Elf64_Shdr *)(f + eh->e_shoff);
    for (int i = 0; i < eh->e_shnum; i++) {
        if (sh[i].sh_type != SHT_SYMTAB) continue;
        Elf64_Sym *s = (Elf64_Sym *)(f + sh[i].sh_offset);
        const char *strtab = (const char *)(f + sh[sh[i].sh_link].sh_offset);
        for (size_t k = 0; k < sh[i].sh_size / sizeof *s && nsyms < 4096; k++)
            if (ELF64_ST_TYPE(s[k].st_info) == STT_FUNC && s[k].st_value) {
                snprintf(syms[nsyms].name, 64, "%s", strtab + s[k].st_name);
                syms[nsyms].addr = s[k].st_value;
                syms[nsyms++].size = s[k].st_size;
            }
    }
    munmap(f, st.st_size);
    close(fd);
}

static uint64_t base;                     /* where the PIE was loaded */

static const char *symbolize(uint64_t pc, uint64_t *off)
{
    for (int i = 0; i < nsyms; i++)
        if (pc >= base + syms[i].addr && pc < base + syms[i].addr + syms[i].size) {
            *off = pc - base - syms[i].addr;
            return syms[i].name;
        }
    return NULL;
}

/* The load address: the first mapping of the executable in /proc/PID/maps. */
static uint64_t find_base(pid_t pid, const char *path)
{
    char maps[64], line[512], real[PATH_MAX];
    snprintf(maps, sizeof maps, "/proc/%d/maps", pid);
    if (!realpath(path, real)) return 0;
    FILE *m = fopen(maps, "r");
    uint64_t lo = 0;
    while (fgets(line, sizeof line, m))
        if (strstr(line, real)) { sscanf(line, "%lx", &lo); break; }
    fclose(m);
    return lo;
}

struct bp { uint64_t addr; long saved; const char *name; int hits; };
static struct bp bps[16];
static int nbps;

static void arm(pid_t pid, struct bp *b)            /* write int3 (0xCC) over the first byte */
{
    b->saved = ptrace(PTRACE_PEEKTEXT, pid, b->addr, 0);
    ptrace(PTRACE_POKETEXT, pid, b->addr, (b->saved & ~0xffL) | 0xcc);
}

static void disarm(pid_t pid, struct bp *b)
{
    ptrace(PTRACE_POKETEXT, pid, b->addr, b->saved);
}

/* Walk the frame-pointer chain. at_entry: we are stopped on a function's first
 * instruction, where the frame isn't set up yet: the return address is at the top of
 * the stack and rbp still belongs to the caller. */
static void backtrace(pid_t pid, uint64_t pc, struct user_regs_struct *r, int at_entry)
{
    uint64_t fp = r->rbp, off = 0;
    const char *n = symbolize(pc, &off);
    printf("    #0 %#lx %s+%lu\n", pc, n ? n : "??", off);
    if (at_entry) {
        pc = ptrace(PTRACE_PEEKDATA, pid, r->rsp, 0);
    } else {
        pc = ptrace(PTRACE_PEEKDATA, pid, fp + 8, 0);
        fp = ptrace(PTRACE_PEEKDATA, pid, fp, 0);
    }
    for (int depth = 1; depth < 16 && pc; depth++) {
        n = symbolize(pc, &off);
        if (n) printf("    #%d %#lx %s+%lu\n", depth, pc, n, off);
        else   printf("    #%d %#lx ?? (outside the program: libc)\n", depth, pc);
        if (!n || !strcmp(n, "main") || !fp) break;
        pc = ptrace(PTRACE_PEEKDATA, pid, fp + 8, 0);   /* saved return address */
        fp = ptrace(PTRACE_PEEKDATA, pid, fp, 0);       /* saved caller rbp     */
    }
}

static void read_string(pid_t pid, uint64_t addr, char *out, size_t n)
{
    size_t i = 0;
    while (i + 1 < n) {
        errno = 0;                                   /* PEEKDATA returns data, so check errno */
        long w = ptrace(PTRACE_PEEKDATA, pid, addr + i, 0);
        if (errno) break;
        for (int k = 0; k < 8 && i + 1 < n; k++, i++)
            if (!(out[i] = (char)(w >> (8 * k)))) return;
    }
    out[i] = 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);               /* interleave cleanly with the program */
    if (argc < 3) { fprintf(stderr, "usage: %s program function... [-- args]\n", argv[0]); return 1; }
    int dash = argc;
    for (int i = 2; i < argc; i++) if (!strcmp(argv[i], "--")) { dash = i; break; }
    load_symbols(argv[1]);

    pid_t pid = fork();
    if (pid == 0) {                                  /* child: ask to be traced, then exec */
        ptrace(PTRACE_TRACEME, 0, 0, 0);
        char *args[64] = {argv[1]};
        for (int i = dash + 1, k = 1; i < argc && k < 63; i++) args[k++] = argv[i];
        execv(argv[1], args);
        perror("execv"); _exit(127);
    }
    int status;
    waitpid(pid, &status, 0);                        /* stopped at the exec */
    base = find_base(pid, argv[1]);
    for (int i = 2; i < dash; i++) {
        for (int k = 0; k < nsyms; k++)
            if (!strcmp(syms[k].name, argv[i])) {
                bps[nbps] = (struct bp){base + syms[k].addr, 0, argv[i], 0};
                arm(pid, &bps[nbps]);
                printf("mdb: breakpoint %d at %s (%#lx)\n", nbps + 1, argv[i], bps[nbps].addr);
                nbps++;
            }
    }
    for (;;) {
        ptrace(PTRACE_CONT, pid, 0, 0);
        waitpid(pid, &status, 0);
        if (WIFEXITED(status)) { printf("mdb: program exited with status %d\n", WEXITSTATUS(status)); break; }
        if (WIFSIGNALED(status)) { printf("mdb: program killed by signal %d\n", WTERMSIG(status)); break; }
        int sig = WSTOPSIG(status);
        struct user_regs_struct r;
        ptrace(PTRACE_GETREGS, pid, 0, &r);
        if (sig != SIGTRAP) {                        /* a real signal: report and pass it on */
            uint64_t off = 0;
            const char *n = symbolize(r.rip, &off);
            printf("mdb: signal %d (%s) at %#llx %s+%lu\n", sig, strsignal(sig), r.rip, n ? n : "??", off);
            backtrace(pid, r.rip, &r, 0);
            ptrace(PTRACE_CONT, pid, 0, sig);
            waitpid(pid, &status, 0);
            if (WIFSIGNALED(status)) printf("mdb: program killed by signal %d\n", WTERMSIG(status));
            break;
        }
        struct bp *b = NULL;                         /* int3 has executed: rip is one past it */
        for (int i = 0; i < nbps; i++) if (bps[i].addr == r.rip - 1) b = &bps[i];
        if (!b) continue;
        b->hits++;
        char s0[40] = "";
        read_string(pid, r.rsi, s0, sizeof s0);
        printf("mdb: hit %d of %s: rdi=%#llx rsi=%#llx (\"%s\") rdx=%lld\n",
               b->hits, b->name, r.rdi, r.rsi, s0, r.rdx);
        backtrace(pid, r.rip - 1, &r, 1);
        r.rip -= 1;                                  /* re-execute the real instruction:  */
        disarm(pid, b);                              /*   restore the original byte,      */
        ptrace(PTRACE_SETREGS, pid, 0, &r);
        ptrace(PTRACE_SINGLESTEP, pid, 0, 0);        /*   execute that one instruction,   */
        waitpid(pid, &status, 0);
        arm(pid, b);                                 /*   and put the breakpoint back.    */
    }
    return 0;
}
