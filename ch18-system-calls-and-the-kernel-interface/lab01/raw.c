/* raw.c: system calls with no C library at all.
 * Build: gcc -O2 -static -nostdlib -ffreestanding -fno-stack-protector -o raw raw.c */
typedef unsigned long u64;

static inline long sys3(long nr, long a, long b, long c)
{
	long ret;
	/* syscall: number in rax, arguments in rdi, rsi, rdx (then r10, r8, r9);
	 * the CPU saves the return address in rcx and the flags in r11, so both are clobbered */
	__asm__ volatile ("syscall" : "=a"(ret) : "a"(nr), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
	return ret;
}

#define SYS_write 1
#define SYS_open 2
#define SYS_getpid 39
#define SYS_exit 60

static long len(const char *s) { long n = 0; while (s[n]) n++; return n; }
static void puts_(const char *s) { sys3(SYS_write, 1, (long)s, len(s)); }
static void putnum(long v)
{
	char buf[24], *p = buf + 23; int neg = v < 0; u64 u = neg ? -(u64)v : (u64)v;
	*p = 0; do { *--p = '0' + u % 10; u /= 10; } while (u);
	if (neg) *--p = '-';
	puts_(p);
}

void _start(void)
{
	puts_("hello from a program with no libc\n");
	puts_("getpid() = "); putnum(sys3(SYS_getpid, 0, 0, 0)); puts_("\n");
	puts_("open(\"/nonexistent\") = "); putnum(sys3(SYS_open, (long)"/nonexistent", 0, 0)); puts_("\n");
	puts_("write(-1, ...) = "); putnum(sys3(SYS_write, -1, (long)"x", 1)); puts_("\n");
	puts_("write(1, (char *)8, 1) = "); putnum(sys3(SYS_write, 1, 8, 1)); puts_("\n");
	puts_("syscall 999 = "); putnum(sys3(999, 0, 0, 0)); puts_("\n");
	sys3(SYS_exit, 42, 0, 0);
	for (;;) ;
}
