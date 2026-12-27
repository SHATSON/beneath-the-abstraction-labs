/* v2p.c: translate virtual addresses to physical with /proc/self/pagemap */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static int pagemap, kpageflags, kpagecount;

/* One 64-bit entry per virtual page (Documentation/admin-guide/mm/pagemap.rst) */
static void show(const char *what, void *addr)
{
	uint64_t e, flags = 0, count = 0;
	long psize = sysconf(_SC_PAGESIZE);
	uintptr_t v = (uintptr_t)addr;
	if (pread(pagemap, &e, 8, (v / psize) * 8) != 8) { perror("pagemap"); exit(1); }
	int present = e >> 63 & 1, swapped = e >> 62 & 1, file_or_shared = e >> 61 & 1,
	    exclusive = e >> 56 & 1, soft_dirty = e >> 55 & 1;
	uint64_t pfn = e & ((1ULL << 55) - 1);
	printf("%-28s virt %#14lx  ", what, (unsigned long)v);
	if (!present) { printf("not present%s\n", swapped ? " (swapped)" : ""); return; }
	if (kpageflags >= 0 && pread(kpageflags, &flags, 8, pfn * 8) != 8) flags = 0;
	if (kpagecount >= 0 && pread(kpagecount, &count, 8, pfn * 8) != 8) count = 0;
	printf("pfn %#8llx  phys %#12llx  %s%s%s mapcount %llu%s%s\n",
	       (unsigned long long)pfn, (unsigned long long)(pfn * psize + v % psize),
	       file_or_shared ? "file/shared " : "anon ", exclusive ? "exclusive " : "",
	       soft_dirty ? "soft-dirty" : "", (unsigned long long)count,
	       flags & (1ULL << 24) ? " zero-page" : "", flags & (1ULL << 17) ? " huge" : "");
}

int main(void)
{
	pagemap = open("/proc/self/pagemap", O_RDONLY);
	kpageflags = open("/proc/kpageflags", O_RDONLY);
	kpagecount = open("/proc/kpagecount", O_RDONLY);
	static int global = 5;
	int local = 6;
	char *p = mmap(NULL, 4 * 4096, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

	show("code (main)", (void *)main);
	show("libc (printf)", (void *)printf);
	show("global variable", &global);
	show("stack variable", &local);
	show("anon page 0, untouched", p);
	volatile char c = p[4096];  (void)c;                 /* read page 1 */
	show("anon page 1, read only", p + 4096);
	c = p[2 * 4096]; (void)c;                            /* read page 2 */
	show("anon page 2, read only", p + 2 * 4096);
	p[3 * 4096] = 1;                                     /* write page 3 */
	show("anon page 3, written", p + 3 * 4096);
	p[2 * 4096] = 1;                                     /* now write page 2 */
	show("anon page 2, after write", p + 2 * 4096);
	return 0;
}
