/* primes.c - count primes below N with a sieve; the same program built natively and as Wasm.
 * Build (native): clang -O2 -o primes primes.c
 * Build (Wasm):   clang --target=wasm32-wasi -O2 -o primes.wasm primes.c
 * Usage: primes [N]   (default 10000000) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int count_primes(int n, char *composite) {
    memset(composite, 0, n);
    int count = 0;
    for (long i = 2; i < n; i++) {
        if (composite[i]) continue;
        count++;
        for (long j = i * i; j < n; j += i) composite[j] = 1;
    }
    return count;
}

int main(int argc, char **argv) {
    int n = argc > 1 ? atoi(argv[1]) : 10000000;
    char *buf = malloc(n);
    if (!buf) { perror("malloc"); return 1; }
    printf("primes below %d: %d (sizeof(void *) = %zu)\n", n, count_primes(n, buf), sizeof(void *));
    free(buf);
    return 0;
}
