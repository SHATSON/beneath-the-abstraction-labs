/* exec.c - Lab 8: put machine code in memory, make the memory executable, and call it.
       exec            call x*x + 1, assembled by hand, for a few values of x
       exec nox        try to run the code before making the page executable
       exec wx         try to change the code after making the page executable
   The page is never writable and executable at the same time (W^X). */
#define _GNU_SOURCE
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

/* int64_t f(int64_t x) { return x * x + 1; } in the System V ABI: x arrives in rdi, the result goes in rax */
static const uint8_t code[] = {
    0x48, 0x0f, 0xaf, 0xff,        /* imul rdi, rdi        */
    0x48, 0x8d, 0x47, 0x01,        /* lea  rax, [rdi + 1]  */
    0xc3,                          /* ret                  */
};

static void on_segv(int sig, siginfo_t *si, void *ctx) {
    (void)sig; (void)ctx;
    char msg[160];
    int n = snprintf(msg, sizeof msg, "SIGSEGV at address %p, si_code %d (%s)\n", si->si_addr, si->si_code,
                     si->si_code == SEGV_ACCERR ? "SEGV_ACCERR: the page exists, but not with this permission" : "other");
    ssize_t r = write(2, msg, n); (void)r;       /* write is async-signal-safe; stdio is not */
    _exit(1);
}

static void show_mapping(void *p) {                   /* print the line of /proc/self/maps that holds p */
    FILE *f = fopen("/proc/self/maps", "r"); char line[256];
    while (fgets(line, sizeof line, f)) {
        unsigned long lo, hi;
        if (sscanf(line, "%lx-%lx", &lo, &hi) == 2 && (unsigned long)p >= lo && (unsigned long)p < hi) printf("  %s", line);
    }
    fclose(f);
}

int main(int argc, char **argv) {
    struct sigaction sa = {0}; sa.sa_sigaction = on_segv; sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);
    long pagesize = sysconf(_SC_PAGESIZE);

    /* 1. a fresh page that we may write but not execute */
    uint8_t *mem = mmap(NULL, pagesize, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (mem == MAP_FAILED) { perror("mmap"); return 1; }
    memcpy(mem, code, sizeof code);
    printf("after mmap and memcpy:\n"); show_mapping(mem);
    int64_t (*f)(int64_t) = (int64_t (*)(int64_t))mem;

    if (argc > 1 && !strcmp(argv[1], "nox")) { printf("calling the code on a non-executable page...\n"); fflush(stdout); f(3); }

    /* 2. make it executable and no longer writable */
    if (mprotect(mem, pagesize, PROT_READ | PROT_EXEC) != 0) { perror("mprotect"); return 1; }
    __builtin___clear_cache((char *)mem, (char *)mem + sizeof code);   /* a no-op on x86, required on Arm */
    printf("after mprotect:\n"); show_mapping(mem);

    for (int64_t x = 0; x <= 4; x++) printf("f(%lld) = %lld\n", (long long)x, (long long)f(x));

    if (argc > 1 && !strcmp(argv[1], "wx")) { printf("patching the code on an executable page...\n"); fflush(stdout); mem[7] = 2; }
    munmap(mem, pagesize);
    return 0;
}
