/* main.c - call assembly from C, and let assembly call back into C.
 * Build: cc -O2 -fno-omit-frame-pointer -o abi main.c abi.o
 *        cc -O2 -fno-omit-frame-pointer -o abi_broken main.c abi_broken.o
 */
#include <stdint.h>
#include <stdio.h>

long sum_array(const long *a, unsigned long n);
long apply_twice(long (*f)(long), long x);

/* Called from assembly. With a frame pointer, rbp = (rsp at entry) - 8,
 * and the ABI promises rsp at entry is 8 mod 16, so rbp must be 0 mod 16. */
__attribute__((noinline)) static long triple(long v)
{
    uintptr_t fp = (uintptr_t)__builtin_frame_address(0);
    printf("  triple(%ld): frame %s aligned\n", v, fp % 16 == 0 ? "is" : "is NOT");
    printf("  as a double: %.1f\n", 3.0 * (double)v);   /* uses SSE registers */
    return 3 * v;
}

int main(void)
{
    long a[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
    printf("sum_array = %ld\n", sum_array(a, 10));
    printf("sum_array(empty) = %ld\n", sum_array(a, 0));
    long r = apply_twice(triple, 7);
    printf("apply_twice(triple, 7) = %ld\n", r);
    return 0;
}
