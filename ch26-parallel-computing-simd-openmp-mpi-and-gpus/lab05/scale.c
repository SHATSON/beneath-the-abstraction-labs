/* scale.c - strong and weak scaling of three kernels with OpenMP.
 *   compute: 200 dependent FMAs per element on data that fits in cache (CPU-bound)
 *   triad:   a[i] = b[i] + s*c[i] over 3 x 128 MB (memory-bound)
 *   app:     a serial setup (40 passes of a random walk that can't be parallelized) + the compute kernel
 * Usage: ./scale strong|weak */
#include <math.h>
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static double compute(float *x, long n)
{
	double t0 = omp_get_wtime();
	#pragma omp parallel for schedule(static)
	for (long i = 0; i < n; i++) {
		float v = x[i];
		for (int k = 0; k < 200; k++) v = v * 0.999f + 0.001f;
		x[i] = v;
	}
	return omp_get_wtime() - t0;
}

static double triad(double *a, const double *b, const double *c, long n)
{
	double t0 = omp_get_wtime();
	#pragma omp parallel for schedule(static)
	for (long i = 0; i < n; i++) a[i] = b[i] + 3.0 * c[i];
	return omp_get_wtime() - t0;
}

static double serial_setup(float *x, long n)	/* each value depends on the previous one */
{
	double t0 = omp_get_wtime();
	unsigned s = 12345;
	float v = 0;
	for (int pass = 0; pass < 40; pass++)
		for (long i = 0; i < n; i++) { s = s * 1103515245u + 12345u; v = 0.5f * v + (s >> 16) * 1e-5f; x[i] += v; }
	return omp_get_wtime() - t0;
}

int main(int argc, char **argv)
{
	int weak = argc > 1 && !strcmp(argv[1], "weak");
	int p = omp_get_max_threads();
	long n1 = 1 << 20;			/* compute/app elements per run at p = 1 */
	long nt1 = 16L << 20;			/* triad elements at p = 1 (3 arrays x 128 MB) */
	long n = weak ? n1 * p : n1, nt = weak ? nt1 * p : nt1;
	if (weak && p > 2) nt = nt1 * 2;	/* memory: cap the triad at 2x */
	float *x = malloc(n * sizeof *x);
	double *a = malloc(nt * 8), *b = malloc(nt * 8), *c = malloc(nt * 8);
	#pragma omp parallel for schedule(static)	/* first touch by the threads that use them */
	for (long i = 0; i < nt; i++) { a[i] = 0; b[i] = 1; c[i] = 2; }
	double best_c = 1e9, best_t = 1e9, best_s = 1e9, best_a = 1e9;
	for (int r = 0; r < 5; r++) {
		for (long i = 0; i < n; i++) x[i] = i * 1e-6f;
		double tc = compute(x, n);
		double tt = triad(a, b, c, nt);
		double ts = serial_setup(x, n);
		double ta = ts + compute(x, n);	/* the "application": setup, then compute */
		if (tc < best_c) best_c = tc;
		if (tt < best_t) best_t = tt;
		if (ts < best_s) best_s = ts;
		if (ta < best_a) best_a = ta;
	}
	printf("%-6s p=%d  compute %7.2f ms   triad %7.2f ms (%5.1f GB/s)   app %7.2f ms (serial part %6.2f ms)\n",
	       weak ? "weak" : "strong", p, best_c * 1e3, best_t * 1e3, 3.0 * 8 * nt / best_t / 1e9, best_a * 1e3, best_s * 1e3);
	return 0;
}
