/* frames.c - three small functions to walk through in GDB.
 * Build: cc -O0 -g -fno-omit-frame-pointer -o frames frames.c
 */
long add3(long a, long b, long c)
{
    long s = a + b;
    return s + c;
}

long caller(long x)
{
    long local = x * 2;
    return add3(local, x, 7) + 1;
}

int main(void)
{
    return (int)caller(5);    /* exit status: 5*2 + 5 + 7 + 1 = 23 */
}
