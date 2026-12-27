// hwydot.cc - the dot product with Google Highway: one source, compiled for every SIMD target
// Highway supports on this CPU, with the best one chosen at run time.
#include <cstdio>
#include <cstdlib>
#include <ctime>
#undef HWY_TARGET_INCLUDE
#define HWY_TARGET_INCLUDE "hwydot.cc"
#include <hwy/foreach_target.h>		// re-includes this file once per target
#include <hwy/highway.h>

HWY_BEFORE_NAMESPACE();
namespace project {
namespace HWY_NAMESPACE {			// a different namespace for each target
namespace hn = hwy::HWY_NAMESPACE;

float Dot(const float *a, const float *b, size_t n)
{
	const hn::ScalableTag<float> d;		// "as many floats as this target's vectors hold"
	const size_t N = hn::Lanes(d);
	auto s0 = hn::Zero(d), s1 = hn::Zero(d), s2 = hn::Zero(d), s3 = hn::Zero(d);
	size_t i = 0;
	for (; i + 4 * N <= n; i += 4 * N) {	// four accumulators, as in Lab 1
		s0 = hn::MulAdd(hn::LoadU(d, a + i), hn::LoadU(d, b + i), s0);
		s1 = hn::MulAdd(hn::LoadU(d, a + i + N), hn::LoadU(d, b + i + N), s1);
		s2 = hn::MulAdd(hn::LoadU(d, a + i + 2 * N), hn::LoadU(d, b + i + 2 * N), s2);
		s3 = hn::MulAdd(hn::LoadU(d, a + i + 3 * N), hn::LoadU(d, b + i + 3 * N), s3);
	}
	for (; i + N <= n; i += N) s0 = hn::MulAdd(hn::LoadU(d, a + i), hn::LoadU(d, b + i), s0);
	float r = hn::GetLane(hn::SumOfLanes(d, hn::Add(hn::Add(s0, s1), hn::Add(s2, s3))));
	for (; i < n; i++) r += a[i] * b[i];	// remainder, scalar
	return r;
}
const char *Name() { return hwy::TargetName(HWY_TARGET); }
size_t Width() { return hn::Lanes(hn::ScalableTag<float>()); }
}  // namespace HWY_NAMESPACE
}  // namespace project
HWY_AFTER_NAMESPACE();

#if HWY_ONCE					// this part is compiled only once
namespace project {
HWY_EXPORT(Dot);				// a table of Dot for every compiled target
HWY_EXPORT(Name);
HWY_EXPORT(Width);
}

static double now() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

int main(int argc, char **argv)
{
	size_t n = argc > 1 ? atol(argv[1]) : 4096;
	float *a = (float *)aligned_alloc(64, n * 4), *b = (float *)aligned_alloc(64, n * 4);
	srand(1);
	for (size_t i = 0; i < n; i++) { a[i] = rand() / (float)RAND_MAX; b[i] = rand() / (float)RAND_MAX; }
	printf("compiled targets:");
	for (int64_t t : hwy::SupportedAndGeneratedTargets()) printf(" %s", hwy::TargetName(t));
	printf("\n");
	for (int64_t target : hwy::SupportedAndGeneratedTargets()) {
		hwy::SetSupportedTargetsForTest(target);	// pretend the CPU supports only this target
		long reps = 1; double t; volatile float r = 0;
		for (;;) {
			double t0 = now();
			for (long k = 0; k < reps; k++) r = HWY_DYNAMIC_DISPATCH(project::Dot)(a, b, n);
			t = now() - t0;
			if (t > 0.2) break;
			reps *= 2;
		}
		printf("%-9s %2zu floats/vector  n = %zu: %6.2f GFLOP/s, result %.6e\n",
		       HWY_DYNAMIC_DISPATCH(project::Name)(), HWY_DYNAMIC_DISPATCH(project::Width)(), n,
		       2.0 * n * reps / t / 1e9, (double)r);
	}
	hwy::SetSupportedTargetsForTest(0);		// back to what the CPU really supports
	printf("default choice: %s\n", HWY_DYNAMIC_DISPATCH(project::Name)());
}
#endif
