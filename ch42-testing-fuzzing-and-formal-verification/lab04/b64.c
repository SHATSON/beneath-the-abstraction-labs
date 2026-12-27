/* b64.c - two base64 decoders that must agree (Lab 4).
 * Both return the decoded length, or -1 for invalid input (bad character, bad padding, bad length).
 * b64_decode_ref is written for clarity; b64_decode_fast decodes four characters per step. */
#include <stddef.h>
#include <string.h>

static int val(unsigned char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

long b64_decode_ref(const char *in, size_t n, unsigned char *out) {
    if (n % 4) return -1;
    size_t pad = 0;
    if (n && in[n - 1] == '=') pad++;
    if (n > 1 && in[n - 2] == '=') pad++;
    unsigned bits = 0; int nbits = 0; long o = 0;
    for (size_t i = 0; i < n - pad; i++) {
        int v = val((unsigned char)in[i]);
        if (v < 0) return -1;
        bits = bits << 6 | v; nbits += 6;
        if (nbits >= 8) { nbits -= 8; out[o++] = (bits >> nbits) & 0xff; }
    }
    if (pad && (bits & ((1u << nbits) - 1))) return -1;   /* unused low bits must be zero */
    return o;
}

static signed char T[256];
static void init(void) { static int done; if (done) return; memset(T, -1, sizeof T);
    for (int c = 0; c < 256; c++) T[c] = (signed char)val((unsigned char)c); done = 1; }

long b64_decode_fast(const char *in, size_t n, unsigned char *out) {
    init();
    if (n % 4) return -1;
    long o = 0;
    for (size_t i = 0; i < n; i += 4) {
        int a = T[(unsigned char)in[i]], b = T[(unsigned char)in[i + 1]];
        int c = T[(unsigned char)in[i + 2]], d = T[(unsigned char)in[i + 3]];
        if (a < 0 || b < 0) return -1;
        out[o++] = (unsigned char)(a << 2 | b >> 4);
        if (in[i + 2] == '=') {                              /* "xx==" : one byte */
            if (in[i + 3] != '=' || (b & 15)) return -1;
            break;
        }
        if (c < 0) return -1;
        out[o++] = (unsigned char)((b & 15) << 4 | c >> 2);
        if (in[i + 3] == '=') { if (c & 3) return -1; break; }   /* "xxx=" : two bytes */
        if (d < 0) return -1;
        out[o++] = (unsigned char)((c & 3) << 6 | d);
    }
    return o;
}
