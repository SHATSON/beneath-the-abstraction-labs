/* big.c - arbitrary-precision unsigned integers: add, multiply, hex I/O.
 * Validated against GMP with random tests.
 * Build: cc -std=c17 -Wall -Wextra -O2 -o big big.c -lgmp
 */
#include <gmp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Little-endian base-2^32 limbs: d[0] is least significant.
 * Invariant: n == 0 for zero, otherwise d[n-1] != 0. */
typedef struct {
    size_t n;
    uint32_t *d;
} big;

static big big_alloc(size_t limbs)
{
    big r = { 0, calloc(limbs ? limbs : 1, sizeof(uint32_t)) };
    if (!r.d) { perror("calloc"); exit(1); }
    return r;
}

static void big_trim(big *a)
{
    while (a->n > 0 && a->d[a->n - 1] == 0)
        a->n--;
}

/* r = a + b. The 64-bit sum of two limbs plus a carry cannot overflow. */
static big big_add(const big *a, const big *b)
{
    size_t n = a->n > b->n ? a->n : b->n;
    big r = big_alloc(n + 1);
    uint64_t carry = 0;
    for (size_t i = 0; i < n; i++) {
        uint64_t s = carry;
        if (i < a->n) s += a->d[i];
        if (i < b->n) s += b->d[i];
        r.d[i] = (uint32_t)s;
        carry = s >> 32;
    }
    r.d[n] = (uint32_t)carry;
    r.n = n + 1;
    big_trim(&r);
    return r;
}

/* r = a * b, schoolbook O(n*m). Each step computes
 * limb*limb + limb + carry <= (2^32-1)^2 + 2(2^32-1) = 2^64 - 1: no overflow. */
static big big_mul(const big *a, const big *b)
{
    big r = big_alloc(a->n + b->n + 1);
    for (size_t i = 0; i < a->n; i++) {
        uint64_t carry = 0;
        for (size_t j = 0; j < b->n; j++) {
            uint64_t t = (uint64_t)a->d[i] * b->d[j] + r.d[i + j] + carry;
            r.d[i + j] = (uint32_t)t;
            carry = t >> 32;
        }
        r.d[i + b->n] = (uint32_t)carry;
    }
    r.n = a->n + b->n;
    big_trim(&r);
    return r;
}

static big big_from_hex(const char *s)
{
    size_t len = strlen(s);
    big r = big_alloc(len / 8 + 1);
    for (size_t i = 0; i < len; i++) {            /* walk from the last digit */
        char c = s[len - 1 - i];
        uint32_t v = (c >= '0' && c <= '9') ? (uint32_t)(c - '0')
                   : (uint32_t)((c | 0x20) - 'a' + 10);
        r.d[i / 8] |= v << (4 * (i % 8));
    }
    r.n = len / 8 + 1;
    big_trim(&r);
    return r;
}

/* Caller frees. Prints the top limb without padding, the rest as 8 digits. */
static char *big_to_hex(const big *a)
{
    char *out = malloc(a->n * 8 + 2);
    if (!out) { perror("malloc"); exit(1); }
    if (a->n == 0) { strcpy(out, "0"); return out; }
    char *p = out + sprintf(out, "%x", a->d[a->n - 1]);
    for (size_t i = a->n - 1; i-- > 0;)
        p += sprintf(p, "%08x", a->d[i]);
    return out;
}

static void random_hex(char *buf, size_t digits)
{
    static const char hex[] = "0123456789abcdef";
    buf[0] = hex[1 + rand() % 15];                 /* no leading zero */
    for (size_t i = 1; i < digits; i++)
        buf[i] = hex[rand() % 16];
    buf[digits] = '\0';
}

int main(void)
{
    /* 1. 100! = 1 * 2 * ... * 100, compared with GMP. */
    big f = big_from_hex("1");
    for (unsigned k = 2; k <= 100; k++) {
        char hk[16];
        snprintf(hk, sizeof hk, "%x", k);
        big kb = big_from_hex(hk);
        big t = big_mul(&f, &kb);
        free(f.d); free(kb.d);
        f = t;
    }
    char *ours = big_to_hex(&f);
    mpz_t g;
    mpz_init(g);
    mpz_fac_ui(g, 100);
    char *theirs = mpz_get_str(NULL, 16, g);
    printf("100! has %zu hex digits; matches GMP: %s\n", strlen(ours),
           strcmp(ours, theirs) == 0 ? "yes" : "NO");
    int fail = strcmp(ours, theirs) != 0;
    free(ours); free(theirs); free(f.d);

    /* 2. Random tests of add and mul with up to 400 hex digits. */
    srand(12345);
    char ha[401], hb[401];
    mpz_t A, B, R;
    mpz_inits(A, B, R, NULL);
    for (int iter = 0; iter < 20000 && !fail; iter++) {
        random_hex(ha, 1 + (size_t)rand() % 400);
        random_hex(hb, 1 + (size_t)rand() % 400);
        big a = big_from_hex(ha), b = big_from_hex(hb);
        mpz_set_str(A, ha, 16);
        mpz_set_str(B, hb, 16);

        big s = big_add(&a, &b), p = big_mul(&a, &b);
        char *hs = big_to_hex(&s), *hp = big_to_hex(&p);
        mpz_add(R, A, B);
        char *gs = mpz_get_str(NULL, 16, R);
        mpz_mul(R, A, B);
        char *gp = mpz_get_str(NULL, 16, R);
        if (strcmp(hs, gs) || strcmp(hp, gp)) {
            printf("MISMATCH on iteration %d\n", iter);
            fail = 1;
        }
        free(hs); free(hp); free(gs); free(gp);
        free(a.d); free(b.d); free(s.d); free(p.d);
    }
    mpz_clears(A, B, R, g, NULL);
    printf("20000 random add/mul tests: %s\n", fail ? "FAILED" : "all match GMP");
    return fail;
}
