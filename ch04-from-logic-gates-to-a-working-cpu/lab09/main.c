/* main.c - real C programs on the processor you built. RV32I only: no multiply or divide
 * hardware, so GCC calls libgcc helpers (__mulsi3, __udivsi3) for * / and %. */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include "mini_printf.h"

#define CONSOLE (*(volatile uint32_t *)0x10000004)

static int printf(const char *fmt, ...)
{
    char buf[128];
    va_list ap;
    va_start(ap, fmt);
    int n = mini_vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    for (char *p = buf; *p; p++) CONSOLE = (uint8_t)*p;
    return n;
}

static uint32_t fib(unsigned n)
{
    uint32_t a = 0, b = 1;
    while (n--) { uint32_t t = a + b; a = b; b = t; }
    return a;
}

static char sieve[10000];
static int count_primes(int n)
{
    int count = 0;
    for (int i = 2; i < n; i++) {
        if (sieve[i]) continue;
        count++;
        for (int j = i + i; j < n; j += i) sieve[j] = 1;
    }
    return count;
}

static uint32_t crc32(const char *s)
{
    uint32_t crc = 0xFFFFFFFFu;
    while (*s) {
        crc ^= (uint8_t)*s++;
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & -(crc & 1));
    }
    return ~crc;
}

static int sorted_ok(void)
{
    static int v[200];
    uint32_t x = 12345;
    for (int i = 0; i < 200; i++) { x = x * 1103515245u + 12345u; v[i] = (int)(x >> 16) % 1000; }
    for (int i = 0; i < 199; i++)                   /* bubble sort */
        for (int j = 0; j < 199 - i; j++)
            if (v[j] > v[j + 1]) { int t = v[j]; v[j] = v[j + 1]; v[j + 1] = t; }
    for (int i = 0; i < 199; i++) if (v[i] > v[i + 1]) return 0;
    return 1;
}

int main(void)
{
    volatile int m = 6789;                        /* volatile: stop GCC folding the arithmetic */
    printf("Hello from a CPU built from gates!\n");
    printf("fib(47)            = %u\n", (unsigned)fib(47));
    printf("primes below 10000 = %d\n", count_primes(10000));
    printf("crc32(\"123456789\") = %08x\n", (unsigned)crc32("123456789"));
    printf("bubble sort of 200 = %s\n", sorted_ok() ? "sorted" : "BROKEN");
    printf("12345 * 6789 / 7   = %d\n", 12345 * m / 7);
    return 0;
}
