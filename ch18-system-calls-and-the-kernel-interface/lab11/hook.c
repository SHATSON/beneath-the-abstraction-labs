/* hook.c: log every open through LD_PRELOAD.
 * gcc -O2 -fPIC -shared -o libhook.so hook.c -ldl ; LD_PRELOAD=./libhook.so PROGRAM */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void logline(const char *fn, const char *path)
{
	char b[512]; int n = snprintf(b, sizeof b, "[hook] %s(\"%s\")\n", fn, path);
	(void)!write(2, b, n);
}

int open(const char *path, int flags, ...)
{
	static int (*real)(const char *, int, ...);
	if (!real) real = dlsym(RTLD_NEXT, "open");
	va_list ap; va_start(ap, flags); int mode = va_arg(ap, int); va_end(ap);
	logline("open", path);
	return real(path, flags, mode);
}

int openat(int dirfd, const char *path, int flags, ...)
{
	static int (*real)(int, const char *, int, ...);
	if (!real) real = dlsym(RTLD_NEXT, "openat");
	va_list ap; va_start(ap, flags); int mode = va_arg(ap, int); va_end(ap);
	logline("openat", path);
	return real(dirfd, path, flags, mode);
}
