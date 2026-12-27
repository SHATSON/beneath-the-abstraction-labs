/* funcs.c - small functions to compare at -O0 and -O2.
 * Build: cc -O0 -c -o funcs_O0.o funcs.c && cc -O2 -c -o funcs_O2.o funcs.c
 * Read:  objdump -d -M intel --no-show-raw-insn funcs_O2.o
 */
#include <stddef.h>
#include <stdint.h>

int square(int x)            { return x * x; }
int times10(int x)           { return x * 10; }
unsigned div7(unsigned x)    { return x / 7; }
int mod8(int x)              { return x % 8; }
int max(int a, int b)        { return a > b ? a : b; }
int is_pow2(unsigned x)      { return x && !(x & (x - 1)); }

long sum_to(long n)          /* 0 + 1 + ... + n */
{
    long s = 0;
    for (long i = 0; i <= n; i++)
        s += i;
    return s;
}

int count_bits(unsigned x)
{
    int c = 0;
    while (x) { c += x & 1; x >>= 1; }
    return c;
}

struct point { int x, y, z; };
int get_z(const struct point *p) { return p->z; }

void scale(float *v, size_t n, float k)
{
    for (size_t i = 0; i < n; i++)
        v[i] *= k;
}
