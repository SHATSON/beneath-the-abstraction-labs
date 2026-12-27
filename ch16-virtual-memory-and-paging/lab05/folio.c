/* folio.c: how big are the page-cache folios behind a mapped file? */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>
#include <unistd.h>
int main(int argc, char **argv)
{
	int fd = open(argv[1], O_RDONLY), pm = open("/proc/self/pagemap", O_RDONLY), kf = open("/proc/kpageflags", O_RDONLY);
	volatile char *p = mmap(0, 8 << 20, PROT_READ, MAP_PRIVATE, fd, 0);
	long start = 0, len = 0;
	for (long i = 0; i <= 2048; i++) {
		uint64_t e = 0, fl = 0;
		if (i < 2048) {
			(void)p[i * 4096];
			if (pread(pm, &e, 8, ((uintptr_t)p / 4096 + i) * 8) != 8) return 1;
			if (pread(kf, &fl, 8, (e & ((1ULL << 55) - 1)) * 8) != 8) return 1;
		}
		int tail = fl >> 16 & 1;              /* KPF_COMPOUND_TAIL */
		if (i == 2048 || !tail) {             /* a head page or an ordinary page starts a new folio */
			if (len) printf("pages %4ld-%4ld: folio of %4ld pages (%ld KiB)\n", start, start + len - 1, len, len * 4);
			start = i; len = 0;
		}
		len++;
	}
	return 0;
}
