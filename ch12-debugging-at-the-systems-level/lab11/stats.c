/* stats.c - a small computation, to see what optimization does to debugging */
#include <stdio.h>

static double mean(const int *v, int n)
{
    long sum = 0;
    for (int i = 0; i < n; i++) sum += v[i];
    return (double)sum / n;
}

static double variance(const int *v, int n)
{
    double m = mean(v, n), acc = 0;
    for (int i = 0; i < n; i++) {
        double d = v[i] - m;
        acc += d * d;
    }
    return acc / (n - 1);
}

int main(void)
{
    int data[] = {4, 8, 15, 16, 23, 42};
    int n = sizeof data / sizeof data[0];
    printf("variance = %.3f\n", variance(data, n));
    return 0;
}
