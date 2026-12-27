/* matrix.c - the same arithmetic in different orders: summing a matrix by rows or by
 * columns, and multiplying matrices with three loop orders plus cache blocking. */
#include <string.h>
#include "bench.h"

#define N 512
static double A[N][N + 8], B[N][N + 8], C[N][N + 8];   /* +8: room for the padded layout */
static int pitch;                                       /* N (unpadded) or N + 8 (padded) */
static volatile double sink;

static double *at(double (*m)[N + 8], int i, int j) { return &((double *)m)[(size_t)i * pitch + j]; }

static void sum_rows(void *a)
{
    (void)a;
    double s = 0;
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) s += *at(A, i, j);
    sink = s;
}
static void sum_cols(void *a)
{
    (void)a;
    double s = 0;
    for (int j = 0; j < N; j++) for (int i = 0; i < N; i++) s += *at(A, i, j);
    sink = s;
}
static void fill(void)                     /* same matrix values whatever the layout */
{
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) {
        *at(A, i, j) = (i + j) % 7;
        *at(B, i, j) = (i * j) % 5;
    }
}

/* C = A x B, three loop orders. ijk walks B down a column (stride N); ikj walks every
 * matrix along rows (stride 1). */
static void mm_ijk(void *a) { (void)a;
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) {
        double s = 0;
        for (int k = 0; k < N; k++) s += *at(A, i, k) * *at(B, k, j);
        *at(C, i, j) = s;
    } }
static void mm_ikj(void *a) { (void)a;
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) *at(C, i, j) = 0;
    for (int i = 0; i < N; i++) for (int k = 0; k < N; k++) {
        double aik = *at(A, i, k);
        for (int j = 0; j < N; j++) *at(C, i, j) += aik * *at(B, k, j);
    } }
#define BS 64                                   /* 3 blocks of 64x64 doubles = 96 KiB: L2 */
static void mm_blocked(void *a) { (void)a;
    for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) *at(C, i, j) = 0;
    for (int ii = 0; ii < N; ii += BS) for (int kk = 0; kk < N; kk += BS) for (int jj = 0; jj < N; jj += BS)
        for (int i = ii; i < ii + BS; i++) for (int k = kk; k < kk + BS; k++) {
            double aik = *at(A, i, k);
            for (int j = jj; j < jj + BS; j++) *at(C, i, j) += aik * *at(B, k, j);
        } }

int main(void)
{
    double tpns = tsc_per_ns();
    printf("summing a %dx%d matrix of doubles (2 MiB):\n", N, N);
    for (pitch = N; pitch <= N + 8; pitch += 8) {
        fill();
        double r = measure(sum_rows, NULL, 11, NULL) / tpns / (N * N);
        double c = measure(sum_cols, NULL, 11, NULL) / tpns / (N * N);
        printf("  row pitch %d doubles: by rows %.2f ns/element, by columns %.2f ns/element\n", pitch, r, c);
    }

    printf("\nmultiplying %dx%d matrices (%.2f GFLOP each):\n", N, N, 2.0 * N * N * N / 1e9);
    double check = -1;
    for (pitch = N; pitch <= N + 8; pitch += 8) {
        fill();
        struct { const char *name; void (*fn)(void *); } v[] = {
            { "ijk", mm_ijk }, { "ikj", mm_ikj }, { "ikj, 64x64 blocks", mm_blocked } };
        for (int k = 0; k < 3; k++) {
            double ms = measure(v[k].fn, NULL, 3, NULL) / tpns / 1e6;
            double s = 0;
            for (int i = 0; i < N; i++) for (int j = 0; j < N; j++) s += *at(C, i, j);
            if (check < 0) check = s;
            printf("  pitch %d, %-18s %8.1f ms  %6.2f GFLOP/s  %s\n", pitch, v[k].name, ms,
                   2.0 * N * N * N / (ms * 1e6), s == check ? "" : "WRONG RESULT");
        }
    }
    return 0;
}
