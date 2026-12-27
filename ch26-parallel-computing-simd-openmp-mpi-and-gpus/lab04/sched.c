/* sched.c - the scalar Mandelbrot of Lab 3, parallelized over rows with OpenMP, under each
 * scheduling policy, then three ways to count the points inside the set.
 * The view (y from -0.2 to 1.1) is deliberately lopsided: the expensive rows are near the top.
 * Usage: OMP_NUM_THREADS=2 ./sched */
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>

#define W 1024
#define H 768
#define MAXIT 1024
static int out[H][W];
static double row_ms[H];

static int mandel(float cx, float cy)
{
	float x = 0, y = 0;
	int it = 0;
	while (it < MAXIT && x * x + y * y <= 4.0f) { float nx = x * x - y * y + cx; y = 2 * x * y + cy; x = nx; it++; }
	return it;
}

static void row(int j)
{
	double t0 = omp_get_wtime();
	for (int i = 0; i < W; i++) out[j][i] = mandel(-2.0f + i * 3.0f / W, -0.2f + j * 1.3f / H);
	row_ms[j] = (omp_get_wtime() - t0) * 1e3;
}

int main(void)
{
	const char *names[] = { "static", "static,1", "dynamic,1", "dynamic,16", "guided" };
	omp_sched_t kinds[] = { omp_sched_static, omp_sched_static, omp_sched_dynamic, omp_sched_dynamic, omp_sched_guided };
	int chunks[] = { 0, 1, 1, 16, 0 };		/* 0 = the default chunk for that kind */
	printf("%d threads\n", omp_get_max_threads());
	for (int s = 0; s < 5; s++) {
		omp_set_schedule(kinds[s], chunks[s]);
		double busy[64] = { 0 };
		double t0 = omp_get_wtime();
		#pragma omp parallel
		{
			double mine = 0;
			#pragma omp for schedule(runtime)	/* the policy set above */
			for (int j = 0; j < H; j++) { row(j); mine += row_ms[j]; }
			busy[omp_get_thread_num()] = mine;
		}
		double t = (omp_get_wtime() - t0) * 1e3;
		long sum = 0;
		for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) sum += out[j][i];
		printf("%-11s %7.1f ms   per-thread busy ms:", names[s], t);
		for (int k = 0; k < omp_get_max_threads(); k++) printf(" %6.1f", busy[k]);
		printf("   checksum %ld\n", sum);
	}
	double first = 0, second = 0;
	for (int j = 0; j < H / 2; j++) first += row_ms[j];
	for (int j = H / 2; j < H; j++) second += row_ms[j];
	printf("work in the first half of the rows: %.1f ms; in the second half: %.1f ms\n", first, second);

	long racy = 0, atomic_n = 0, reduced = 0;
	double t0 = omp_get_wtime();
	#pragma omp parallel for
	for (int j = 0; j < H; j++)
		for (int i = 0; i < W; i++)
			if (out[j][i] == MAXIT) racy++;		/* data race: unsynchronized read-modify-write */
	double t1 = omp_get_wtime();
	#pragma omp parallel for
	for (int j = 0; j < H; j++)
		for (int i = 0; i < W; i++)
			if (out[j][i] == MAXIT) {
				#pragma omp atomic
				atomic_n++;			/* correct, but every increment is a shared atomic */
			}
	double t2 = omp_get_wtime();
	#pragma omp parallel for reduction(+:reduced)	/* private copies, combined at the end */
	for (int j = 0; j < H; j++)
		for (int i = 0; i < W; i++)
			if (out[j][i] == MAXIT) reduced++;
	double t3 = omp_get_wtime();
	printf("points in the set: racy %ld (%.2f ms), atomic %ld (%.2f ms), reduction %ld (%.2f ms)\n",
	       racy, (t1 - t0) * 1e3, atomic_n, (t2 - t1) * 1e3, reduced, (t3 - t2) * 1e3);
	return 0;
}
