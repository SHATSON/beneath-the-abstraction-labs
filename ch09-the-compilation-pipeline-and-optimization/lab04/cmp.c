/* cmp.c - the comparison in its own translation unit: invisible to the caller's compiler. */
int cmp_int_extern(const void *a, const void *b)
{
    int x = *(const int *)a, y = *(const int *)b;
    return (x > y) - (x < y);
}
