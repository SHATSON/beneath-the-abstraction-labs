/* lat.c - is the single-accumulator loop limited by add latency or FMA latency?
 * The same 4-wide loop with a separate multiply and add, and with one fused multiply-add. */
#include <immintrin.h>
#include <stdio.h>
#include <time.h>
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static float a[4096], b[4096];
__attribute__((noinline, target("avx2,fma"))) static float mul_add(void)
{
	__m128 s = _mm_setzero_ps();
	for (int i = 0; i < 4096; i += 4) s = _mm_add_ps(s, _mm_mul_ps(_mm_loadu_ps(a + i), _mm_loadu_ps(b + i)));
	return s[0];
}
__attribute__((noinline, target("avx2,fma"))) static float fused(void)
{
	__m128 s = _mm_setzero_ps();
	for (int i = 0; i < 4096; i += 4) s = _mm_fmadd_ps(_mm_loadu_ps(a + i), _mm_loadu_ps(b + i), s);
	return s[0];
}
int main(void)
{
	for (int i = 0; i < 4096; i++) a[i] = b[i] = 1e-3f * i;
	float (*f[2])(void) = { mul_add, fused };
	const char *name[2] = { "mul + add (4 wide)", "fma (4 wide)" };
	for (int k = 0; k < 2; k++) {
		volatile float r;
		double t0 = now();
		for (int rep = 0; rep < 200000; rep++) r = f[k]();
		double t = now() - t0;
		(void)r;
		printf("%-20s %.2f ns per vector step\n", name[k], t / (200000.0 * 1024) * 1e9);
	}
}
