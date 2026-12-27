/* ulib.h - a very small C library for programs running on the kernel */
#pragma once
#include "syscall.h"
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
void printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void fprintf(int fd, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
void *malloc(size_t n);
int atoi(const char *s);
