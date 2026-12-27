/* square.c - one small program, followed through every stage of the pipeline. */
#include <stdio.h>

#define SQUARE(x) ((x) * (x))

static int sum_squares(int n)
{
    int total = 0;
    for (int i = 1; i <= n; i++)
        total += SQUARE(i);
    return total;
}

int main(void)
{
    printf("%d\n", sum_squares(10));
    return 0;
}
