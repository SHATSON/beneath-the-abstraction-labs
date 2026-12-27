/* po.c: does MADV_PAGEOUT swap pages that were MADV_FREEd and then rewritten? */
#define _GNU_SOURCE
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#define SIZE (64UL << 20)
static long swapkb(char *p)                 /* Swap: of the mapping containing p */
{
	char l[256]; long v = 0; int in = 0; unsigned long a, b;
	FILE *f = fopen("/proc/self/smaps", "r");
	while (fgets(l, sizeof l, f)) {
		if (sscanf(l, "%lx-%lx ", &a, &b) == 2 && strchr(l, '-') < strchr(l, ' ')) {
			in = (unsigned long)p >= a && (unsigned long)p < b; continue;
		}
		if (in && sscanf(l, "Swap: %ld", &v) == 1) break;
	}
	fclose(f); return v;
}
int main(int c, char **v)
{
	char *p = mmap(NULL, SIZE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (c > 1 && v[1][0] == 'f') { memset(p, 'B', SIZE); madvise(p, SIZE, MADV_FREE); }
	if (c > 1 && v[1][0] == 'd') { memset(p, 'B', SIZE); madvise(p, SIZE, MADV_DONTNEED); }
	memset(p, 'C', SIZE);
	int r = madvise(p, SIZE, MADV_PAGEOUT);
	printf("%-10s pageout ret %d, swap %ld KiB\n", c > 1 ? v[1] : "fresh", r, swapkb(p));
	madvise(p, SIZE, MADV_PAGEOUT);
	printf("%-10s second pageout, swap %ld KiB\n", c > 1 ? v[1] : "fresh", swapkb(p));
}
