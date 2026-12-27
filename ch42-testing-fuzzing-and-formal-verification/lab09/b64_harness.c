/* b64_harness.c - CBMC: for EVERY input of length 0..N (all 256 byte values in every position),
   the fast decoder must return what the reference returns and write the same bytes. */
#include <assert.h>
#include <stddef.h>
#ifndef N
#define N 8
#endif
long b64_decode_ref(const char *in, size_t n, unsigned char *out);
long b64_decode_fast(const char *in, size_t n, unsigned char *out);
size_t nondet_size_t(void);

int main(void) {
    char in[N];                      /* uninitialised locals are nondeterministic in CBMC */
    unsigned char a[N], b[N];
    size_t n = nondet_size_t();
    __CPROVER_assume(n <= N);
    long ra = b64_decode_ref(in, n, a);
    long rb = b64_decode_fast(in, n, b);
    assert(ra == rb);
    for (long i = 0; i < ra; i++) assert(a[i] == b[i]);
    return 0;
}
