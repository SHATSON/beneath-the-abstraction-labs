/* bench.c - test the hand-written string functions, then benchmark them.
 * Build: cc -std=c17 -O2 -o bench bench.c strfuncs.o
 */
#define _POSIX_C_SOURCE 199309L
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

size_t my_strlen_byte(const char *s);
size_t my_strlen_sse2(const char *s);
void *my_memcpy(void *dst, const void *src, size_t n);
void *my_memset(void *dst, int c, size_t n);

/* Calls through volatile function pointers so the compiler cannot
 * replace glibc's functions with its own inline versions. */
static size_t (*volatile glibc_strlen)(const char *) = strlen;
static void *(*volatile glibc_memcpy)(void *, const void *, size_t) = memcpy;

static double now(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

int main(void)
{
    enum { MAX = 1 << 20 };
    char *buf = malloc(MAX + 64), *dst = malloc(MAX + 64);
    if (!buf || !dst) return 1;

    /* 1. Correctness: every start offset 0..63, many lengths. */
    unsigned long checks = 0;
    for (size_t off = 0; off < 64; off++) {
        for (size_t len = 0; len < 300; len++) {
            memset(buf, 'x', 400);
            buf[off + len] = '\0';
            size_t want = strlen(buf + off);
            if (my_strlen_byte(buf + off) != want || my_strlen_sse2(buf + off) != want) {
                printf("strlen FAIL off=%zu len=%zu\n", off, len);
                return 1;
            }
            memset(dst, 0, 400);
            if (my_memcpy(dst + off, buf, len) != dst + off || memcmp(dst + off, buf, len)) {
                printf("memcpy FAIL\n");
                return 1;
            }
            my_memset(dst, 0xAB, len);
            for (size_t i = 0; i < len; i++)
                if ((unsigned char)dst[i] != 0xAB) { printf("memset FAIL\n"); return 1; }
            checks++;
        }
    }
    printf("correctness: %lu cases passed\n\n", checks);

    /* 2. Speed for short, medium and long inputs. */
    size_t sizes[] = { 16, 256, 4096, 1 << 20 };
    printf("%-10s %14s %14s %14s %14s %14s\n", "bytes", "strlen_byte", "strlen_sse2",
           "glibc strlen", "rep movsb", "glibc memcpy");
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
        size_t n = sizes[s];
        memset(buf, 'x', n);
        buf[n] = '\0';
        long reps = (long)(200000000 / (n + 32));
        double t[5];
        volatile size_t sink = 0;

        double t0 = now();
        for (long r = 0; r < reps; r++) sink += my_strlen_byte(buf);
        t[0] = now() - t0; t0 = now();
        for (long r = 0; r < reps; r++) sink += my_strlen_sse2(buf);
        t[1] = now() - t0; t0 = now();
        for (long r = 0; r < reps; r++) sink += glibc_strlen(buf);
        t[2] = now() - t0; t0 = now();
        for (long r = 0; r < reps; r++) my_memcpy(dst, buf, n);
        t[3] = now() - t0; t0 = now();
        for (long r = 0; r < reps; r++) glibc_memcpy(dst, buf, n);
        t[4] = now() - t0;

        printf("%-10zu", n);
        for (int i = 0; i < 5; i++)
            printf(" %9.2f GB/s", (double)n * (double)reps / t[i] / 1e9);
        printf("\n");
    }
    free(buf);
    free(dst);
    return 0;
}
