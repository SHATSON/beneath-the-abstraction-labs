/* roof.c - sweep arithmetic intensity: y[i] = p(x[i]) for a polynomial of degree K evaluated with
 * Horner's rule (K FMAs = 2K flops per element, 16 bytes of memory traffic per element in double).
 * Two sizes: one that fits in L2, one far larger than the L3. Usage: OMP_NUM_THREADS=2 ./roof */
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>

#define MAXK 1024
static double coef[MAXK + 1];

/* Written the obvious way: one element at a time, a chain of K dependent FMAs per element. */
static void poly(const double *restrict x, double *restrict y, long n, int K)
{
	#pragma omp parallel for schedule(static)
	for (long i = 0; i < n; i++) {
		double v = x[i], acc = coef[K];
		for (int k = K - 1; k >= 0; k--) acc = acc * v + coef[k];
		y[i] = acc;
	}
}

/* The same arithmetic, restructured: 64 elements at a time, the element loop innermost, so the
 * compiler vectorizes it into 8 independent AVX-512 FMA chains (enough to cover 4-cycle latency
 * on 2 FMA ports). Assumes n is a multiple of 64. */
static void poly_blocked(const double *restrict x, double *restrict y, long n, int K)
{
	#pragma omp parallel for schedule(static)
	for (long i0 = 0; i0 < n; i0 += 64) {
		double v[64], acc[64];
		for (int j = 0; j < 64; j++) v[j] = x[i0 + j], acc[j] = coef[K];
		for (int k = K - 1; k >= 0; k--) {
			double c = coef[k];
			for (int j = 0; j < 64; j++) acc[j] = acc[j] * v[j] + c;
		}
		for (int j = 0; j < 64; j++) y[i0 + j] = acc[j];
	}
}

int main(int argc, char **argv)
{
	void (*f)(const double *, double *, long, int) = argc > 1 ? poly_blocked : poly;
	printf("kernel: %s\n", argc > 1 ? "blocked" : "simple");
	for (int k = 0; k <= MAXK; k++) coef[k] = 1.0 / (k + 2);
	long sizes[2] = { 16 * 1024, 1L << 26 };	/* 2 x 128 KB per array (in L2) and 2 x 512 MB */
	const char *names[2] = { "L2", "DRAM" };
	printf("%-5s %5s %8s %10s %10s\n", "data", "K", "AI", "GFLOP/s", "GB/s");
	for (int s = 0; s < 2; s++) {
		long n = sizes[s];
		double *x = malloc(n * sizeof(double)), *y = malloc(n * sizeof(double));
		#pragma omp parallel for schedule(static)
		for (long i = 0; i < n; i++) x[i] = 0.5 + 1e-9 * i, y[i] = 0;	/* first touch by the right thread */
		for (int K = 1; K <= MAXK; K *= 2) {
			long reps = (s == 0 ? 400000000L : 1000000000L) * (argc > 1 ? 4 : 1) / (n * (long)(K + 4)) + 1;
			f(x, y, n, K);			/* warm up */
			double t0 = omp_get_wtime();
			for (long r = 0; r < reps; r++) f(x, y, n, K);
			double t = (omp_get_wtime() - t0) / reps;
			double flops = 2.0 * K * n, bytes = 16.0 * n;
			printf("%-5s %5d %8.3f %10.2f %10.2f\n", names[s], K, flops / bytes, flops / t / 1e9, bytes / t / 1e9);
		}
		double chk = 0;
		for (long i = 0; i < n; i += n / 7) chk += y[i];
		printf("# check %.6f\n", chk);
		free(x); free(y);
	}
	return 0;
}
