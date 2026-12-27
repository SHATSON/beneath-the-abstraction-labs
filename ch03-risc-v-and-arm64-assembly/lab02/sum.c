/* sum.c - a tiny function to single-step under QEMU's GDB stub.
 * Build: riscv64-linux-gnu-gcc -O1 -g -static -o sum-rv64 sum.c
 *        aarch64-linux-gnu-gcc -O1 -g -static -o sum-a64 sum.c
 */
long sum(const long *a, long n)
{
    long s = 0;
    for (long i = 0; i < n; i++)
        s += a[i];
    return s;
}

int main(void)
{
    long data[] = { 3, 1, 4, 1, 5 };
    return (int)sum(data, 5);       /* exit status 14 */
}
