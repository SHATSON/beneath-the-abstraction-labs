/* sumsq.c - a loop the optimizer will turn into a formula. */
int sum_squares(int n)
{
    int total = 0;
    for (int i = 1; i <= n; i++)
        total += i * i;
    return total;
}
