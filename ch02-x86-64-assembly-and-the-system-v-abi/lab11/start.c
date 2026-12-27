/* start.c - a program with no C library: our own _start reads argc, argv,
 * envp and the auxiliary vector straight off the initial stack.
 * Build: cc -std=c17 -O2 -static -nostdlib -ffreestanding -fno-stack-protector -o start start.c
 */
typedef unsigned long u64;

/* The kernel jumps here with rsp pointing at argc. There is no return
 * address on the stack, so this must not be a normal C function. */
__asm__(
    ".global _start\n"
    "_start:\n"
    "    xor  %ebp, %ebp\n"        /* mark the outermost frame for debuggers */
    "    mov  %rsp, %rdi\n"        /* arg 1 = pointer to the initial stack */
    "    and  $-16, %rsp\n"        /* align the stack as the ABI requires */
    "    call cstart\n"
    "    hlt\n");                  /* cstart never returns */

static long sys3(long n, long a, long b, long c)
{
    long ret;
    __asm__ volatile("syscall"
                     : "=a"(ret)
                     : "a"(n), "D"(a), "S"(b), "d"(c)
                     : "rcx", "r11", "memory");   /* syscall clobbers rcx and r11 */
    return ret;
}

static u64 slen(const char *s) { u64 n = 0; while (s[n]) n++; return n; }
static void puts_(const char *s) { sys3(1, 1, (long)s, (long)slen(s)); }

static void putnum(u64 v, int base)
{
    char buf[32];
    int i = 31;
    buf[i] = '\0';
    do { buf[--i] = "0123456789abcdef"[v % base]; v /= base; } while (v);
    if (base == 16) { buf[--i] = 'x'; buf[--i] = '0'; }
    puts_(buf + i);
}

static const char *auxname(u64 type)
{
    switch (type) {
    case 3:  return "AT_PHDR   (program headers)";
    case 5:  return "AT_PHNUM  (number of headers)";
    case 6:  return "AT_PAGESZ (page size)";
    case 9:  return "AT_ENTRY  (entry point)";
    case 11: return "AT_UID";
    case 25: return "AT_RANDOM (16 random bytes)";
    case 31: return "AT_EXECFN (path executed)";
    case 33: return "AT_SYSINFO_EHDR (vDSO)";
    default: return 0;
    }
}

__attribute__((noreturn, used)) void cstart(u64 *sp)
{
    u64 argc = sp[0];
    char **argv = (char **)(sp + 1);
    char **envp = argv + argc + 1;            /* skip argv and its NULL */
    u64 nenv = 0;
    while (envp[nenv]) nenv++;
    u64 *auxv = (u64 *)(envp + nenv + 1);     /* skip envp and its NULL */

    puts_("argc = "); putnum(argc, 10); puts_("\n");
    for (u64 i = 0; i < argc; i++) {
        puts_("argv["); putnum(i, 10); puts_("] = "); puts_(argv[i]); puts_("\n");
    }
    puts_("environment variables: "); putnum(nenv, 10); puts_("\n");
    for (u64 *a = auxv; a[0] != 0; a += 2) {  /* (type, value) pairs, 0-terminated */
        const char *name = auxname(a[0]);
        if (!name) continue;
        puts_("  "); puts_(name); puts_(" = ");
        if (a[0] == 31) puts_((const char *)a[1]); else putnum(a[1], a[0] == 5 || a[0] == 6 || a[0] == 11 ? 10 : 16);
        puts_("\n");
    }
    puts_("initial rsp = "); putnum((u64)sp, 16); puts_("\n");
    sys3(60, (long)argc, 0, 0);               /* exit(argc) */
    __builtin_unreachable();
}
