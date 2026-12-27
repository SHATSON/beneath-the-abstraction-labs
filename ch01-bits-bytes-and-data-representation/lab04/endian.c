/* endian.c - detect byte order three ways and test portable byte swapping. */
#include <arpa/inet.h>   /* htonl, for cross-checking */
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* 1. Inspect the first byte of a known integer through memcpy. */
static int little_by_memcpy(void)
{
    uint32_t one = 1;
    uint8_t first;
    memcpy(&first, &one, 1);
    return first == 1;
}

/* 2. Type punning through a union (allowed in C, not in C++). */
static int little_by_union(void)
{
    union { uint32_t u; uint8_t b[4]; } x = { .u = 0x01020304 };
    return x.b[0] == 0x04;
}

/* 3. At compile time, using macros GCC and Clang predefine. */
static int little_at_compile_time(void)
{
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    return 1;
#else
    return 0;
#endif
}

/* Portable byte swap. GCC and Clang recognise this pattern and emit a
 * single bswap (x86) or rev (ARM) instruction at -O2. */
static uint32_t bswap32(uint32_t x)
{
    return (x >> 24) | ((x >> 8) & 0x0000FF00u) |
           ((x << 8) & 0x00FF0000u) | (x << 24);
}

/* Endian-independent loads: build the value from bytes explicitly.
 * These give the same answer on every machine. */
static uint32_t load_be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 |
           (uint32_t)p[2] << 8  | (uint32_t)p[3];
}

static uint32_t load_le32(const uint8_t *p)
{
    return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 |
           (uint32_t)p[1] << 8  | (uint32_t)p[0];
}

int main(void)
{
    printf("memcpy test  : %s-endian\n", little_by_memcpy() ? "little" : "big");
    printf("union test   : %s-endian\n", little_by_union() ? "little" : "big");
    printf("compile time : %s-endian\n", little_at_compile_time() ? "little" : "big");

    const uint8_t wire[4] = { 0xDE, 0xAD, 0xBE, 0xEF };
    printf("load_be32    : 0x%08" PRIX32 "\n", load_be32(wire));
    printf("load_le32    : 0x%08" PRIX32 "\n", load_le32(wire));

    /* htonl swaps on little-endian hosts and does nothing on big-endian. */
    unsigned failures = 0;
    for (uint64_t i = 0; i <= UINT32_MAX; i += 65537) {
        uint32_t v = (uint32_t)i;
        uint32_t ours = little_by_memcpy() ? bswap32(v) : v;
        if (ours != htonl(v))
            failures++;
    }
    printf("bswap32 vs htonl: %u mismatches\n", failures);
    return failures != 0;
}
