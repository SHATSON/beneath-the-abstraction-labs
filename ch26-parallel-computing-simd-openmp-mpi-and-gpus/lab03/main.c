/* main.c - the ISPC kernels against plain C and against AVX-512 intrinsics.
 * Usage: ./main */
#include <immintrin.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "kernels_ispc.h"

static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

#define W 1024
#define H 768
#define MAXIT 256
static const float X0 = -2.0f, Y0 = -1.125f, DX = 3.0f / W, DY = 2.25f / H;

static void mandel_c(int *out)
{
	for (int j = 0; j < H; j++)
		for (int i = 0; i < W; i++) {
			float cx = X0 + i * DX, cy = Y0 + j * DY, x = 0, y = 0;
			int it = 0;
			while (it < MAXIT && x * x + y * y <= 4.0f) {
				float nx = x * x - y * y + cx;
				y = 2.0f * x * y + cy;
				x = nx;
				it++;
			}
			out[j * W + i] = it;
		}
}

/* The same algorithm by hand: 16 points per vector, a mask of the lanes still iterating. */
__attribute__((target("avx512f"))) static void mandel_avx512(int *out)
{
	const __m512 four = _mm512_set1_ps(4.0f), two = _mm512_set1_ps(2.0f);
	const __m512 lane = _mm512_setr_ps(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15);
	for (int j = 0; j < H; j++)
		for (int i = 0; i < W; i += 16) {
			__m512 cx = _mm512_fmadd_ps(_mm512_add_ps(_mm512_set1_ps((float)i), lane), _mm512_set1_ps(DX), _mm512_set1_ps(X0));
			__m512 cy = _mm512_set1_ps(Y0 + j * DY);
			__m512 x = _mm512_setzero_ps(), y = x;
			__m512i it = _mm512_setzero_si512();
			__mmask16 active = 0xffff;
			for (int k = 0; k < MAXIT && active; k++) {
				__m512 x2 = _mm512_mul_ps(x, x), y2 = _mm512_mul_ps(y, y);
				active &= _mm512_cmp_ps_mask(_mm512_add_ps(x2, y2), four, _CMP_LE_OQ);
				it = _mm512_mask_add_epi32(it, active, it, _mm512_set1_epi32(1));	/* count only active lanes */
				__m512 nx = _mm512_add_ps(_mm512_sub_ps(x2, y2), cx);
				y = _mm512_fmadd_ps(_mm512_mul_ps(two, x), y, cy);
				x = nx;
			}
			_mm512_storeu_si512(out + j * W + i, it);
		}
}

static long checksum(const int *p) { long s = 0; for (int k = 0; k < W * H; k++) s += p[k]; return s; }

static double best_of(int runs, void (*f)(int *), int *out)
{
	double best = 1e9;
	for (int r = 0; r < runs; r++) { double t0 = now(); f(out); double t = now() - t0; if (t < best) best = t; }
	return best;
}
static void mandel_ispc(int *out) { mandelbrot(X0, Y0, DX, DY, W, H, MAXIT, out); }

int main(void)
{
	static int a[W * H], b[W * H], c[W * H];
	double tc = best_of(3, mandel_c, a), ti = best_of(3, mandel_ispc, b), tv = best_of(3, mandel_avx512, c);
	long diff_i = 0, diff_v = 0;
	for (int k = 0; k < W * H; k++) { diff_i += a[k] != b[k]; diff_v += a[k] != c[k]; }
	printf("mandelbrot %dx%d, max %d iterations (checksum of C version %ld)\n", W, H, MAXIT, checksum(a));
	printf("  C scalar        %7.1f ms\n", tc * 1e3);
	printf("  ISPC            %7.1f ms  %5.1fx   %ld pixels differ from C\n", ti * 1e3, tc / ti, diff_i);
	printf("  AVX-512 by hand %7.1f ms  %5.1fx   %ld pixels differ from C\n", tv * 1e3, tc / tv, diff_v);

	int n = 4096;
	float *x = aligned_alloc(64, n * 4), *y = aligned_alloc(64, n * 4);
	srand(1);
	for (int i = 0; i < n; i++) { x[i] = rand() / (float)RAND_MAX; y[i] = rand() / (float)RAND_MAX; }
	long reps = 1; double t; volatile float r = 0;
	for (;;) { double t0 = now(); for (long k = 0; k < reps; k++) r = dot(x, y, n); t = now() - t0; if (t > 0.2) break; reps *= 2; }
	printf("dot product n = %d: ISPC %.2f GFLOP/s, result %.6e\n", n, 2.0 * n * reps / t / 1e9, (double)r);
	return 0;
}
