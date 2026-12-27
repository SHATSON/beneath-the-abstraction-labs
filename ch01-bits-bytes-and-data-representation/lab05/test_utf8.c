/* test_utf8.c - exhaustive round trip, known-bad inputs, and a glibc cross-check.
 * Build: cc -std=c17 -Wall -Wextra -O2 -fsanitize=address,undefined -o test_utf8 test_utf8.c
 */
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "utf8.h"

int main(void)
{
    /* 1. Every scalar value must round-trip; every surrogate must be refused. */
    unsigned long checked = 0;
    for (uint32_t cp = 0; cp <= 0x10FFFF; cp++) {
        uint8_t buf[4];
        int n = utf8_encode(cp, buf);
        if (cp >= 0xD800 && cp <= 0xDFFF) {
            if (n != 0) { printf("FAIL: encoded surrogate U+%04X\n", cp); return 1; }
            continue;
        }
        uint32_t back;
        if (n == 0 || utf8_decode(buf, (size_t)n, &back) != n || back != cp) {
            printf("FAIL: round trip U+%04X\n", cp);
            return 1;
        }
        checked++;
    }
    printf("round trip ok for %lu scalar values\n", checked);

    /* 2. Classic malformed sequences must be rejected. */
    struct { const char *name; uint8_t bytes[4]; size_t len; } bad[] = {
        { "lone continuation",     { 0x80 },                   1 },
        { "overlong '/' (C0 AF)",  { 0xC0, 0xAF },             2 },
        { "overlong NUL (E0 80 80)", { 0xE0, 0x80, 0x80 },     3 },
        { "surrogate U+D800",      { 0xED, 0xA0, 0x80 },       3 },
        { "above U+10FFFF",        { 0xF4, 0x90, 0x80, 0x80 }, 4 },
        { "truncated 3-byte",      { 0xE2, 0x82 },             2 },
        { "invalid lead F8",       { 0xF8, 0x88, 0x80, 0x80 }, 4 },
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        uint32_t cp;
        int r = utf8_decode(bad[i].bytes, bad[i].len, &cp);
        printf("%-26s -> %s\n", bad[i].name, r < 0 ? "rejected" : "ACCEPTED (bug!)");
        if (r >= 0) return 1;
    }

    /* 3. Cross-check against glibc's decoder on every 2- and 3-byte input. */
    if (!setlocale(LC_CTYPE, "C.UTF-8")) {
        puts("C.UTF-8 locale not available; skipping glibc cross-check");
        return 0;
    }
    unsigned long disagreements = 0, total = 0;
    for (uint32_t x = 0; x < (1u << 24); x++) {
        uint8_t s[3] = { (uint8_t)(x >> 16), (uint8_t)(x >> 8), (uint8_t)x };
        if (s[0] < 0xC0) continue;        /* only multi-byte lead bytes */
        uint32_t ours_cp = 0;
        int ours = utf8_decode(s, 3, &ours_cp);
        mbstate_t st;
        memset(&st, 0, sizeof st);
        wchar_t wc = 0;
        size_t theirs = mbrtowc(&wc, (const char *)s, 3, &st);
        int theirs_ok = theirs >= 1 && theirs <= 3;
        int ours_ok = ours > 0;
        total++;
        if (ours_ok != theirs_ok || (ours_ok && ((size_t)ours != theirs || (uint32_t)wc != ours_cp))) {
            if (disagreements < 5)
                printf("disagree on %02X %02X %02X: ours=%d glibc=%d\n",
                       s[0], s[1], s[2], ours,
                       theirs == (size_t)-1 ? -1 : theirs == (size_t)-2 ? -2 : (int)theirs);
            disagreements++;
        }
    }
    printf("glibc cross-check: %lu inputs, %lu disagreements\n", total, disagreements);
    return 0;
}
