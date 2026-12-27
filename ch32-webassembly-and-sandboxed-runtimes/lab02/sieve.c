/* sieve.c - count_primes with no C library at all: a freestanding Wasm module that exports
 * one function and uses a static buffer in its linear memory.
 * Build: clang --target=wasm32 -O2 -nostdlib -Wl,--no-entry -Wl,--export=count_primes \
 *          -o sieve.wasm sieve.c */
static char composite[1 << 20];             /* 1 MiB of linear memory, zero-initialized */

int count_primes(int n) {
    if (n > (int)sizeof composite) return -1;
    for (int i = 0; i < n; i++) composite[i] = 0;
    int count = 0;
    for (int i = 2; i < n; i++) {
        if (composite[i]) continue;
        count++;
        if (i > n / i) continue;            /* i*i would overflow: the Lab 1 bug */
        for (int j = i * i; j < n; j += i) composite[j] = 1;
    }
    return count;
}
