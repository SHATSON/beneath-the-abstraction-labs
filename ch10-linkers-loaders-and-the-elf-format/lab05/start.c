/* start.c - no libc, no crt files: our own _start, linked by calling ld ourselves. */
static long sys3(long n, long a, long b, long c)
{
    long r;
    __asm__ volatile("syscall" : "=a"(r) : "a"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return r;
}

/* Every "plugin" put in the section named "registry" ends up between two symbols the
 * linker defines for us: __start_registry and __stop_registry. */
struct entry { const char *name; int len; };
#define REGISTER(n) static const struct entry reg_##n \
    __attribute__((used, section("registry"))) = { #n "\n", sizeof(#n) }
REGISTER(alpha);
REGISTER(beta);
REGISTER(gamma);
extern const struct entry __start_registry[], __stop_registry[];

extern char banner_start[], banner_end[];       /* defined in our linker script */

void _start(void)
{
    sys3(1, 1, (long)banner_start, banner_end - banner_start);
    for (const struct entry *e = __start_registry; e < __stop_registry; e++)
        sys3(1, 1, (long)e->name, e->len);
    sys3(60, 0, 0, 0);                          /* exit(0) */
    __builtin_unreachable();
}
