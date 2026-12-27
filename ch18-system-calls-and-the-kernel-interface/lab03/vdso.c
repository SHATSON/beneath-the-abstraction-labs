/* vdso.c: find the vDSO the kernel mapped into this process, and save a copy of it */
#include <stdio.h>
#include <string.h>
#include <sys/auxv.h>

int main(void)
{
	unsigned long base = getauxval(AT_SYSINFO_EHDR);        /* the kernel passes its address at exec */
	printf("vDSO at %#lx (from the auxiliary vector)\n", base);
	FILE *m = fopen("/proc/self/maps", "r"); char line[256];
	while (fgets(line, sizeof line, m))
		if (strstr(line, "[vdso]") || strstr(line, "[vvar") || strstr(line, "[vsyscall]")) fputs(line, stdout);
	unsigned long start, end;
	rewind(m);
	while (fgets(line, sizeof line, m))
		if (strstr(line, "[vdso]") && sscanf(line, "%lx-%lx", &start, &end) == 2) {
			FILE *o = fopen("vdso.so", "w"); fwrite((void *)start, 1, end - start, o); fclose(o);
			printf("saved %lu bytes to vdso.so\n", end - start);
		}
	return 0;
}
