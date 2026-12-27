/* ulib.c - start-up code and the small C library */
#include <stdarg.h>
#include "ulib.h"

int main(int argc, char **argv);

/* The kernel starts us here with argc in RDI and argv in RSI (see sys_spawn). */
__attribute__((noreturn, section(".text.start"))) void _start(int argc, char **argv)
{
    exit(main(argc, argv));
}

size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return (unsigned char)*a - (unsigned char)*b; }
void *memcpy(void *d, const void *s, size_t n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, size_t n) { char *a = d; while (n--) *a++ = c; return d; }
int atoi(const char *s) { int v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0'; return v; }

/* malloc: a bump allocator on top of sbrk; free() is not provided. */
void *malloc(size_t n)
{
    n = (n + 15) & ~15UL;
    void *p = sbrk(n);
    return p == (void *)-1 ? NULL : p;
}

/* printf builds the output in a buffer and makes one write() per call. */
struct out { int fd; char buf[512]; int n; };
static void out_c(struct out *o, char c) { if (o->n == sizeof o->buf) { write(o->fd, o->buf, o->n); o->n = 0; } o->buf[o->n++] = c; }
static void out_num(struct out *o, uint64_t v, int base, int width, char pad, int neg)
{
    char t[24]; int i = 0;
    do { t[i++] = "0123456789abcdef"[v % base]; v /= base; } while (v);
    if (neg) t[i++] = '-';
    while (i < width) t[i++] = pad;
    while (i) out_c(o, t[--i]);
}
static void vfmt(struct out *o, const char *f, va_list ap)
{
    for (; *f; f++) {
        if (*f != '%') { out_c(o, *f); continue; }
        f++;
        int left = 0, width = 0, l = 0; char pad = ' ';
        if (*f == '-') { left = 1; f++; }
        if (*f == '0') { pad = '0'; f++; }
        while (*f >= '0' && *f <= '9') width = width * 10 + *f++ - '0';
        while (*f == 'l') { l = 1; f++; }
        switch (*f) {
        case 'd': { int64_t v = l ? va_arg(ap, int64_t) : va_arg(ap, int); out_num(o, v < 0 ? -v : v, 10, width, pad, v < 0); break; }
        case 'u': out_num(o, l ? va_arg(ap, uint64_t) : va_arg(ap, unsigned), 10, width, pad, 0); break;
        case 'x': out_num(o, l ? va_arg(ap, uint64_t) : va_arg(ap, unsigned), 16, width, pad, 0); break;
        case 'c': out_c(o, va_arg(ap, int)); break;
        case 's': { const char *s = va_arg(ap, const char *); int n = strlen(s);
                    if (!left) for (; n < width; n++) out_c(o, ' ');
                    while (*s) out_c(o, *s++);
                    if (left) for (; n < width; n++) out_c(o, ' ');
                    break; }
        default: out_c(o, *f);
        }
    }
}
void printf(const char *fmt, ...) { struct out o = { 1, {0}, 0 }; va_list ap; va_start(ap, fmt); vfmt(&o, fmt, ap); va_end(ap); if (o.n) write(1, o.buf, o.n); }
void fprintf(int fd, const char *fmt, ...) { struct out o = { fd, {0}, 0 }; va_list ap; va_start(ap, fmt); vfmt(&o, fmt, ap); va_end(ap); if (o.n) write(fd, o.buf, o.n); }
