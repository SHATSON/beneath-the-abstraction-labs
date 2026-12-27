/* transpose.c - transpose a 2048x2048 matrix of doubles (32 MiB each way), naively or in
 * square tiles. Usage: ./transpose naive|tiled [tile]   */
#include <string.h>
#include "bench.h"

#define N 2048
static double (*A)[N], (*B)[N];
static int tile = 16;

static void naive(void *arg)
{
    (void)arg;
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++)
            B[j][i] = A[i][j];                  /* reads along rows, writes down columns */
}

static void tiled(void *arg)
{
    (void)arg;
    for (int ii = 0; ii < N; ii += tile)
        for (int jj = 0; jj < N; jj += tile)
            for (int i = ii; i < ii + tile; i++)
                for (int j = jj; j < jj + tile; j++)
                    B[j][i] = A[i][j];
}

int main(int argc, char **argv)
{
    int t = argc > 1 && !strcmp(argv[1], "tiled");
    if (argc > 2) tile = atoi(argv[2]);
    A = aligned_alloc(64, sizeof(double) * N * N);
    B = aligned_alloc(64, sizeof(double) * N * N);
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) A[i][j] = i * N + j;
    memset(B, 0, sizeof(double) * N * N);
    double ms = measure(t ? tiled : naive, NULL, 3, NULL) / tsc_per_ns() / 1e6;
    int ok = 1;                                 /* check the answer */
    for (int i = 0; i < N && ok; i += 37) for (int j = 0; j < N; j += 41) ok &= B[j][i] == A[i][j];
    printf("%-6s tile %-4d %8.1f ms  %s\n", t ? "tiled" : "naive", t ? tile : 0, ms, ok ? "correct" : "WRONG");
    return 0;
}
