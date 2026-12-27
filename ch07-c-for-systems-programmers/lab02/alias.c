/* alias.c - strict aliasing: the compiler may assume pointers to different types never
 * point to the same object. Breaking that rule is undefined behavior. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* The compiler may assume *f can't change *i, because int and float are different types. */
__attribute__((noinline)) int store_then_read(int *i, float *f)
{
    *i = 1;
    *f = 2.0f;
    return *i;                         /* at -O2: "return 1", without reading memory */
}

/* The classic "fast" way to get a float's bits: undefined behavior. */
__attribute__((noinline)) uint32_t bits_cast(float x) { return *(uint32_t *)&x; }

/* The correct way: memcpy. Compilers turn it into a single register move. */
__attribute__((noinline)) uint32_t bits_memcpy(float x)
{
    uint32_t u;
    memcpy(&u, &x, sizeof u);
    return u;
}

int main(void)
{
    int storage;
    int r = store_then_read(&storage, (float *)&storage);   /* same address, two types */
    printf("store_then_read returned %d (0x%08x)\n", r, (unsigned)r);
    printf("bits of 1.5f: cast 0x%08x, memcpy 0x%08x\n", bits_cast(1.5f), bits_memcpy(1.5f));
    return 0;
}
