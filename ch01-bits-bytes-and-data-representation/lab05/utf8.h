/* utf8.h - a small, strict UTF-8 encoder and decoder (RFC 3629). */
#ifndef UTF8_H
#define UTF8_H
#include <stddef.h>
#include <stdint.h>

/* Encode code point cp into out. Returns the byte count (1-4), or 0 if cp
 * is not a Unicode scalar value (a surrogate or above U+10FFFF). */
static inline int utf8_encode(uint32_t cp, uint8_t out[4])
{
    if (cp < 0x80) {
        out[0] = (uint8_t)cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (uint8_t)(0xC0 | (cp >> 6));
        out[1] = (uint8_t)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp >= 0xD800 && cp <= 0xDFFF)
        return 0;                                  /* UTF-16 surrogates */
    if (cp < 0x10000) {
        out[0] = (uint8_t)(0xE0 | (cp >> 12));
        out[1] = (uint8_t)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (uint8_t)(0x80 | (cp & 0x3F));
        return 3;
    }
    if (cp <= 0x10FFFF) {
        out[0] = (uint8_t)(0xF0 | (cp >> 18));
        out[1] = (uint8_t)(0x80 | ((cp >> 12) & 0x3F));
        out[2] = (uint8_t)(0x80 | ((cp >> 6) & 0x3F));
        out[3] = (uint8_t)(0x80 | (cp & 0x3F));
        return 4;
    }
    return 0;
}

/* Decode one code point from s (n bytes available). Returns the number of
 * bytes consumed (1-4), or -1 for any invalid or truncated sequence:
 * bad lead byte, bad continuation byte, overlong form, surrogate, or a
 * value above U+10FFFF. */
static inline int utf8_decode(const uint8_t *s, size_t n, uint32_t *cp)
{
    if (n == 0)
        return -1;
    uint8_t c = s[0];
    int len;
    uint32_t min, v;

    if (c < 0x80) {
        *cp = c;
        return 1;
    } else if ((c & 0xE0) == 0xC0) {
        len = 2; min = 0x80;    v = c & 0x1F;
    } else if ((c & 0xF0) == 0xE0) {
        len = 3; min = 0x800;   v = c & 0x0F;
    } else if ((c & 0xF8) == 0xF0) {
        len = 4; min = 0x10000; v = c & 0x07;
    } else {
        return -1;                                  /* 10xxxxxx or 11111xxx */
    }
    if ((size_t)len > n)
        return -1;                                  /* truncated */
    for (int i = 1; i < len; i++) {
        if ((s[i] & 0xC0) != 0x80)
            return -1;                              /* not a continuation */
        v = (v << 6) | (s[i] & 0x3F);
    }
    if (v < min || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF))
        return -1;                                  /* overlong / out of range */
    *cp = v;
    return len;
}
#endif
