// sycl.cpp - SYCL 2020 with AdaptiveCpp: the Mandelbrot kernel of Labs 3 and 9 with buffers and
// accessors, SAXPY with unified shared memory (USM), and a built-in reduction.
#include <sycl/sycl.hpp>
#include <chrono>
#include <cstdio>
#include <vector>

static double ms_since(std::chrono::steady_clock::time_point t0)
{
	return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

int main()
{
	sycl::queue q;		// default selector: picks the "best" available device
	std::printf("device: %s\n", q.get_device().get_info<sycl::info::device::name>().c_str());

	// 1. Mandelbrot with a buffer: the runtime decides where the data lives and copies it back
	constexpr int W = 1024, H = 768, MAXIT = 256;
	std::vector<int> img(W * H);
	for (int rep = 0; rep < 4; rep++) {
		auto t0 = std::chrono::steady_clock::now();
		{
			sycl::buffer<int, 2> buf(img.data(), sycl::range<2>(H, W));
			q.submit([&](sycl::handler &h) {
				sycl::accessor out(buf, h, sycl::write_only, sycl::no_init);
				h.parallel_for(sycl::range<2>(H, W), [=](sycl::id<2> idx) {
					int j = idx[0], i = idx[1];
					float cx = -2.0f + i * (3.0f / W), cy = -1.125f + j * (2.25f / H), x = 0, y = 0;
					int it = 0;
					while (it < MAXIT && x * x + y * y <= 4.0f) {
						float nx = x * x - y * y + cx;
						y = 2.0f * x * y + cy;
						x = nx;
						it++;
					}
					out[idx] = it;
				});
			});
		}	// the buffer's destructor waits for the kernel and writes back into img
		std::printf("mandel run %d: %.1f ms\n", rep, ms_since(t0));
	}
	long sum = 0;
	for (int v : img) sum += v;
	std::printf("mandel checksum %ld\n", sum);

	// 2. SAXPY with USM: plain pointers, explicit waits
	const size_t N = size_t(1) << 24;
	float *x = sycl::malloc_shared<float>(N, q), *y = sycl::malloc_shared<float>(N, q);
	for (size_t i = 0; i < N; i++) x[i] = 1.0f, y[i] = float(i % 7);
	for (int rep = 0; rep < 3; rep++) {
		auto t0 = std::chrono::steady_clock::now();
		q.parallel_for(sycl::range<1>(N), [=](sycl::id<1> i) { y[i] = 2.0f * x[i] + y[i]; }).wait();
		double t = ms_since(t0);
		std::printf("saxpy run %d: %.1f ms (%.1f GB/s)\n", rep, t, 12.0 * N / t / 1e6);
	}
	std::printf("y[0..3] = %g %g %g %g\n", y[0], y[1], y[2], y[3]);

	// 3. A reduction: the sum of y, with SYCL 2020's reduction object
	float *total = sycl::malloc_shared<float>(1, q);
	double exact = 0;
	for (size_t i = 0; i < N; i++) exact += y[i];
	for (int rep = 0; rep < 3; rep++) {
		*total = 0;
		auto t0 = std::chrono::steady_clock::now();
		q.parallel_for(sycl::range<1>(N), sycl::reduction(total, sycl::plus<float>()),
			       [=](sycl::id<1> i, auto &acc) { acc += y[i]; }).wait();
		double t = ms_since(t0);
		std::printf("reduction run %d: %.1f ms, float sum %.1f, double sum %.1f\n", rep, t, *total, exact);
	}
	// 4. The same sum by hand: 256 work-items, each sums a contiguous chunk, then one atomic add
	for (int rep = 0; rep < 3; rep++) {
		*total = 0;
		const size_t G = 256, chunk = N / G;
		auto t0 = std::chrono::steady_clock::now();
		q.parallel_for(sycl::range<1>(G), [=](sycl::id<1> g) {
			float s = 0;
			for (size_t i = g[0] * chunk; i < (g[0] + 1) * chunk; i++) s += y[i];
			sycl::atomic_ref<float, sycl::memory_order::relaxed, sycl::memory_scope::device> a(*total);
			a += s;
		}).wait();
		std::printf("chunked run %d: %.1f ms, float sum %.1f\n", rep, ms_since(t0), *total);
	}
	sycl::free(x, q); sycl::free(y, q); sycl::free(total, q);
	return 0;
}
