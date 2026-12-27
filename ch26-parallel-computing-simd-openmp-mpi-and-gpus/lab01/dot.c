/* dot.c - single-precision dot product, six ways. Usage: ./dot N   (floats per array)
 * Prints GFLOP/s for each version (2 flops per element) and the result it computed. */
#include <immintrin.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

__attribute__((noinline)) static float dot_scalar(const float *a, const float *b, long n)
{
	float s = 0;
	for (long i = 0; i < n; i++) s += a[i] * b[i];	/* one long dependency chain through s */
	return s;
}

__attribute__((noinline, target("sse"))) static float dot_sse(const float *a, const float *b, long n)
{
	__m128 s = _mm_setzero_ps();
	for (long i = 0; i < n; i += 4)
		s = _mm_add_ps(s, _mm_mul_ps(_mm_loadu_ps(a + i), _mm_loadu_ps(b + i)));
	float t[4]; _mm_storeu_ps(t, s);
	return t[0] + t[1] + t[2] + t[3];
}

__attribute__((noinline, target("avx2,fma"))) static float dot_avx2(const float *a, const float *b, long n)
{
	__m256 s = _mm256_setzero_ps();
	for (long i = 0; i < n; i += 8)
		s = _mm256_fmadd_ps(_mm256_loadu_ps(a + i), _mm256_loadu_ps(b + i), s);	/* s += a*b, fused */
	float t[8]; _mm256_storeu_ps(t, s);
	float r = 0; for (int k = 0; k < 8; k++) r += t[k];
	return r;
}

__attribute__((noinline, target("avx512f"))) static float dot_avx512(const float *a, const float *b, long n)
{
	__m512 s = _mm512_setzero_ps();
	for (long i = 0; i < n; i += 16)
		s = _mm512_fmadd_ps(_mm512_loadu_ps(a + i), _mm512_loadu_ps(b + i), s);
	return _mm512_reduce_add_ps(s);
}

/* Four independent accumulators: four FMAs can be in flight at once instead of one. */
__attribute__((noinline, target("avx512f"))) static float dot_avx512x4(const float *a, const float *b, long n)
{
	__m512 s0 = _mm512_setzero_ps(), s1 = s0, s2 = s0, s3 = s0;
	for (long i = 0; i < n; i += 64) {
		s0 = _mm512_fmadd_ps(_mm512_loadu_ps(a + i), _mm512_loadu_ps(b + i), s0);
		s1 = _mm512_fmadd_ps(_mm512_loadu_ps(a + i + 16), _mm512_loadu_ps(b + i + 16), s1);
		s2 = _mm512_fmadd_ps(_mm512_loadu_ps(a + i + 32), _mm512_loadu_ps(b + i + 32), s2);
		s3 = _mm512_fmadd_ps(_mm512_loadu_ps(a + i + 48), _mm512_loadu_ps(b + i + 48), s3);
	}
	return _mm512_reduce_add_ps(_mm512_add_ps(_mm512_add_ps(s0, s1), _mm512_add_ps(s2, s3)));
}

static double exact(const float *a, const float *b, long n)	/* reference in double precision */
{
	double s = 0;
	for (long i = 0; i < n; i++) s += (double)a[i] * b[i];
	return s;
}

typedef float (*dotfn)(const float *, const float *, long);

static void bench(const char *name, dotfn f, const float *a, const float *b, long n)
{
	long reps = 1;
	double t;
	volatile float r = 0;
	for (;;) {				/* grow the repetition count until a run takes 0.2 s */
		double t0 = now();
		for (long k = 0; k < reps; k++) r = f(a, b, n);
		t = now() - t0;
		if (t > 0.2) break;
		reps *= 2;
	}
	printf("%-14s %7.2f GFLOP/s   result %.6e\n", name, 2.0 * n * reps / t / 1e9, (double)r);
}

int main(int argc, char **argv)
{
	long n = argc > 1 ? atol(argv[1]) : 4096;	/* a multiple of 64 */
	float *a = aligned_alloc(64, n * sizeof *a), *b = aligned_alloc(64, n * sizeof *b);
	srand(1);
	for (long i = 0; i < n; i++) { a[i] = rand() / (float)RAND_MAX; b[i] = rand() / (float)RAND_MAX; }
	printf("n = %ld floats per array (%.1f KB both), exact result %.6e\n", n, 2.0 * n * 4 / 1024, exact(a, b, n));
	bench("scalar", dot_scalar, a, b, n);
	bench("sse", dot_sse, a, b, n);
	bench("avx2+fma", dot_avx2, a, b, n);
	bench("avx512", dot_avx512, a, b, n);
	bench("avx512 x4", dot_avx512x4, a, b, n);
	return 0;
}
