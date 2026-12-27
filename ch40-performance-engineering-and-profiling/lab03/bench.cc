// bench.cc - Lab 3: micro-benchmarks with Google Benchmark.
//   BM_SumUnused     sums a vector and throws the result away: the compiler may delete the loop
//   BM_Sum           the same sum, with the result passed to benchmark::DoNotOptimize
//   BM_Chase         follows a random cycle through an array: one dependent load per step
// Both BM_Sum and BM_Chase run over sizes from 16 KB to 64 MB, to show the caches.
#include <benchmark/benchmark.h>
#include <cstdint>
#include <numeric>
#include <vector>

static std::vector<uint32_t> make_vec(size_t bytes) {
    std::vector<uint32_t> v(bytes / sizeof(uint32_t));
    std::iota(v.begin(), v.end(), 1);
    return v;
}

static void BM_SumUnused(benchmark::State &state) {
    auto v = make_vec(state.range(0));
    for (auto _ : state) {
        uint64_t sum = 0;
        for (uint32_t x : v) sum += x;            // the result is never used
    }
    state.SetBytesProcessed(int64_t(state.iterations()) * state.range(0));
}
BENCHMARK(BM_SumUnused)->Arg(1 << 20);

static void BM_Sum(benchmark::State &state) {
    auto v = make_vec(state.range(0));
    for (auto _ : state) {
        uint64_t sum = 0;
        for (uint32_t x : v) sum += x;
        benchmark::DoNotOptimize(sum);            // the compiler must assume sum is used
    }
    state.SetBytesProcessed(int64_t(state.iterations()) * state.range(0));
}
BENCHMARK(BM_Sum)->RangeMultiplier(4)->Range(16 << 10, 64 << 20);

static void BM_Chase(benchmark::State &state) {
    size_t n = state.range(0) / sizeof(uint32_t);
    std::vector<uint32_t> next(n);
    std::iota(next.begin(), next.end(), 0);
    uint64_t x = 88172645463325252ull;
    for (size_t i = n - 1; i > 0; i--) {          // Sattolo's algorithm: one cycle through every element
        x ^= x << 13; x ^= x >> 7; x ^= x << 17;
        std::swap(next[i], next[x % i]);
    }
    uint32_t p = 0;
    for (auto _ : state) {
        for (int k = 0; k < 1024; k++) p = next[p];
        benchmark::DoNotOptimize(p);
    }
    state.SetItemsProcessed(int64_t(state.iterations()) * 1024);   // items/s = loads/s
}
BENCHMARK(BM_Chase)->RangeMultiplier(4)->Range(16 << 10, 64 << 20);

BENCHMARK_MAIN();
