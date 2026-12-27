/* kprintf.c - formatted output to the serial port and the framebuffer */
#include <stdarg.h>
#include "io.h"
#include "kernel.h"
#include "spinlock.h"

static spinlock_t print_lock;     /* Lab 11: one CPU prints at a time */

static void putc_all(char c) { serial_putc(c); fb_putc(c); }

static void put_num(uint64_t v, int base, int width, char pad, bool neg)
{
    char buf[24];
    int i = 0;
    do { buf[i++] = "0123456789abcdef"[v % base]; v /= base; } while (v);
    if (neg) buf[i++] = '-';
    while (i < width) buf[i++] = pad;
    while (i) putc_all(buf[--i]);
}

static void vkprintf(const char *fmt, va_list ap)
{
    for (; *fmt; fmt++) {
        if (*fmt != '%') { putc_all(*fmt); continue; }
        fmt++;
        char pad = ' ';
        int width = 0, longs = 0;
        bool left = false;
        if (*fmt == '-') { left = true; fmt++; }
        if (*fmt == '0') { pad = '0'; fmt++; }
        while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        while (*fmt == 'l') { longs++; fmt++; }
        switch (*fmt) {
        case 'd': { int64_t v = longs ? va_arg(ap, int64_t) : va_arg(ap, int);
                    put_num(v < 0 ? -(uint64_t)v : (uint64_t)v, 10, width, pad, v < 0); break; }
        case 'u': put_num(longs ? va_arg(ap, uint64_t) : va_arg(ap, unsigned), 10, width, pad, false); break;
        case 'x': put_num(longs ? va_arg(ap, uint64_t) : va_arg(ap, unsigned), 16, width, pad, false); break;
        case 'p': putc_all('0'); putc_all('x'); put_num((uint64_t)va_arg(ap, void *), 16, 16, '0', false); break;
        case 'c': putc_all((char)va_arg(ap, int)); break;
        case 's': { const char *s = va_arg(ap, const char *); if (!s) s = "(null)";
                    int n = strlen(s);
                    if (!left) for (; n < width; n++) putc_all(' ');
                    while (*s) putc_all(*s++);
                    if (left) for (; n < width; n++) putc_all(' ');
                    break; }
        case '%': putc_all('%'); break;
        default:  putc_all('%'); putc_all(*fmt); break;
        }
    }
}

void kprintf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    spin_lock(&print_lock);
    vkprintf(fmt, ap);
    spin_unlock(&print_lock);
    va_end(ap);
}

void panic(const char *fmt, ...)
{
    cli();
    print_lock.locked = 0;            /* a panic may happen while printing: take the lock over */
    va_list ap;
    va_start(ap, fmt);
    kprintf("\nKERNEL PANIC: ");
    vkprintf(fmt, ap);
    va_end(ap);
    kprintf("\nSystem halted.\n");
    halt_forever();
}
