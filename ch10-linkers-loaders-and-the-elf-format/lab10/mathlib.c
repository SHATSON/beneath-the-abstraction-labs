/* mathlib.c - a library whose exported function is also used internally. */
#define API __attribute__((visibility("default")))

API int step(int x)                 /* exported: part of the public API */
{
    return (int)(((unsigned)x * 1103515245u + 12345u) & 0x7fffffffu);   /* unsigned: no overflow UB */
}

API int run(int n)                  /* calls step() n times */
{
    int x = 1;
    for (int i = 0; i < n; i++) x = step(x);
    return x;
}

int helper_a(int x) { return x + 1; }   /* not meant to be public... */
int helper_b(int x) { return x + 2; }
