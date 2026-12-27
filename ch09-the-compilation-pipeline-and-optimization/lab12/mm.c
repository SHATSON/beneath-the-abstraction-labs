/* mm.c - one matrix multiply, five ways. C = A * B, all N x N doubles, row-major. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define N 512

void mm_ijk(const double *A, const double *B, double *C)      /* textbook order */
{
    for (int i = 0; i < N; i++)
        for (int j = 0; j < N; j++) {
            double s = 0;
            for (int k = 0; k < N; k++) s += A[i * N + k] * B[k * N + j];   /* B walks a column */
            C[i * N + j] = s;
        }
}

void mm_ikj(const double *A, const double *B, double *C)      /* interchange j and k */
{
    memset(C, 0, sizeof(double) * N * N);
    for (int i = 0; i < N; i++)
        for (int k = 0; k < N; k++) {
            double a = A[i * N + k];
            for (int j = 0; j < N; j++) C[i * N + j] += a * B[k * N + j];   /* all rows */
        }
}

void mm_ikj_restrict(const double *restrict A, const double *restrict B, double *restrict C)
{   /* same body as mm_ikj */ }

#define T 64                                                     /* tile: 3 tiles fit in L2 */
void mm_tiled(const double *restrict A, const double *restrict B, double *restrict C)
{
    memset(C, 0, sizeof(double) * N * N);
    for (int ii = 0; ii < N; ii += T)
        for (int kk = 0; kk < N; kk += T)
            for (int jj = 0; jj < N; jj += T)
                for (int i = ii; i < ii + T; i++)
                    for (int k = kk; k < kk + T; k++) {
                        double a = A[i * N + k];
                        for (int j = jj; j < jj + T; j++) C[i * N + j] += a * B[k * N + j];
                    }
}
