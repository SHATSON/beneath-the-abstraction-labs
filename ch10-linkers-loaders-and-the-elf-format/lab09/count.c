/* count.c - an LD_PRELOAD library that counts malloc/free in any dynamically linked program. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>

static void *(*real_malloc)(size_t);
static void (*real_free)(void *);
static unsigned long n_malloc, n_free, bytes;
static int report_fd = 2;

/* Many programs close stderr before exiting (coreutils does), so keep our own copy. */
__attribute__((constructor)) static void setup(void)
{
    int fd = fcntl(2, F_DUPFD_CLOEXEC, 100);
    if (fd >= 0) report_fd = fd;
}

void *malloc(size_t n)
{
    if (!real_malloc) real_malloc = (void *(*)(size_t))dlsym(RTLD_NEXT, "malloc");
    n_malloc++;
    bytes += n;
    return real_malloc(n);
}

void free(void *p)
{
    if (!real_free) real_free = (void (*)(void *))dlsym(RTLD_NEXT, "free");
    if (p) n_free++;
    real_free(p);
}

__attribute__((destructor)) static void report(void)
{
    char buf[128];        /* no printf: it may call malloc while we are reporting */
    int len = snprintf(buf, sizeof buf, "[count] malloc %lu (%lu bytes), free %lu\n", n_malloc, bytes, n_free);
    if (write(report_fd, buf, len) < 0) { }   /* nothing useful to do on failure */
}
