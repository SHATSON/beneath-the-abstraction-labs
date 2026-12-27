/* fuzz_b64.c - differential fuzz target: the two decoders must return the same result (Lab 4). */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
long b64_decode_ref(const char *in, size_t n, unsigned char *out);
long b64_decode_fast(const char *in, size_t n, unsigned char *out);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    unsigned char *a = malloc(size + 1), *b = malloc(size + 1);
    long ra = b64_decode_ref((const char *)data, size, a);
    long rb = b64_decode_fast((const char *)data, size, b);
    if (ra != rb || (ra > 0 && memcmp(a, b, (size_t)ra) != 0))
        __builtin_trap();                          /* disagreement: one of them is wrong */
    free(a); free(b);
    return 0;
}
