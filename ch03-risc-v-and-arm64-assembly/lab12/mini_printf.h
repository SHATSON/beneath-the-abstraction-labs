/* mini_printf.h - a small freestanding printf family. */
#ifndef MINI_PRINTF_H
#define MINI_PRINTF_H
#include <stdarg.h>
#include <stddef.h>

int mini_vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap);
int mini_snprintf(char *buf, size_t cap, const char *fmt, ...);
#endif
