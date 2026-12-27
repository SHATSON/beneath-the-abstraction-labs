/* mini_printf.c - a small, freestanding vsnprintf. No libc, no floating point.
 * Supports: %d %i %u %x %X %o %c %s %p %%, the flags '-' and '0',
 * a field width (number or '*'), and the length modifiers l, ll, z.
 */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include "mini_printf.h"

typedef struct {
    char  *buf;
    size_t cap, len;          /* len counts every character, even ones that don't fit */
} out_t;

static void emit(out_t *o, char c)
{
    if (o->len + 1 < o->cap) o->buf[o->len] = c;
    o->len++;
}

/* Write s (n chars) padded to width, honoring '-' (left) and '0' (zero fill).
 * With zero fill, a leading '-' or "0x" prefix stays in front of the zeros. */
static void field(out_t *o, const char *s, int n, int width, int left, int zero, int prefix_len)
{
    int pad = width > n ? width - n : 0;
    if (!left && !zero) while (pad-- > 0) emit(o, ' ');
    for (int i = 0; i < prefix_len; i++) emit(o, s[i]);
    if (!left && zero) while (pad-- > 0) emit(o, '0');
    for (int i = prefix_len; i < n; i++) emit(o, s[i]);
    if (left) while (pad-- > 0) emit(o, ' ');
}

int mini_vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap)
{
    out_t o = { buf, cap, 0 };
    for (; *fmt; fmt++) {
        if (*fmt != '%') { emit(&o, *fmt); continue; }
        fmt++;
        int left = 0, zero = 0, width = 0, lng = 0, size = 0;
        for (;; fmt++) {                                   /* flags */
            if (*fmt == '-') left = 1;
            else if (*fmt == '0') zero = 1;
            else break;
        }
        if (*fmt == '*') {                                 /* width */
            width = va_arg(ap, int);
            if (width < 0) { left = 1; width = -width; }
            fmt++;
        } else {
            while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        }
        while (*fmt == 'l') { lng++; fmt++; }              /* length */
        if (*fmt == 'z') { size = 1; fmt++; }
        if (left) zero = 0;                                /* '-' overrides '0' */

        char tmp[32];                                      /* digits, built backward */
        int n = 0, prefix = 0;
        char *p = tmp + sizeof tmp;
        switch (*fmt) {
        case 'd': case 'i': {
            long long v = lng >= 2 ? va_arg(ap, long long) : lng == 1 ? va_arg(ap, long)
                        : size ? (long long)va_arg(ap, ptrdiff_t) : va_arg(ap, int);
            unsigned long long u = v < 0 ? 0ull - (unsigned long long)v : (unsigned long long)v;
            do { *--p = (char)('0' + u % 10); u /= 10; } while (u);
            if (v < 0) { *--p = '-'; prefix = 1; }
            n = (int)(tmp + sizeof tmp - p);
            field(&o, p, n, width, left, zero, prefix);
            break;
        }
        case 'u': case 'x': case 'X': case 'o': case 'p': {
            unsigned long long u;
            if (*fmt == 'p') u = (uintptr_t)va_arg(ap, void *);
            else u = lng >= 2 ? va_arg(ap, unsigned long long) : lng == 1 ? va_arg(ap, unsigned long)
                   : size ? va_arg(ap, size_t) : va_arg(ap, unsigned int);
            unsigned base = (*fmt == 'u') ? 10 : (*fmt == 'o') ? 8 : 16;
            const char *digits = (*fmt == 'X') ? "0123456789ABCDEF" : "0123456789abcdef";
            do { *--p = digits[u % base]; u /= base; } while (u);
            if (*fmt == 'p') { *--p = 'x'; *--p = '0'; prefix = 2; }
            n = (int)(tmp + sizeof tmp - p);
            field(&o, p, n, width, left, zero, prefix);
            break;
        }
        case 'c':
            tmp[0] = (char)va_arg(ap, int);
            field(&o, tmp, 1, width, left, 0, 0);
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            int len = 0;
            while (s[len]) len++;
            field(&o, s, len, width, left, 0, 0);
            break;
        }
        case '%':
            emit(&o, '%');
            break;
        default:                                            /* unknown: print it literally */
            emit(&o, '%');
            if (*fmt) emit(&o, *fmt); else fmt--;
            break;
        }
    }
    if (cap) buf[o.len < cap ? o.len : cap - 1] = '\0';
    return (int)o.len;
}

int mini_snprintf(char *buf, size_t cap, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = mini_vsnprintf(buf, cap, fmt, ap);
    va_end(ap);
    return n;
}
