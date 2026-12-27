/* stencil.c - a 5-point Gauss-Seidel sweep on an N x N grid, blocked into B x B tiles.
 * serial:    tiles in row-major order, one sweep after another
 * for:       one sweep at a time, tiles on an anti-diagonal in parallel (a barrier per diagonal)
 * tasks:     every tile of every sweep is a task; depend() clauses encode exactly which tiles it
 *            needs, so later sweeps start while earlier ones are still finishing (no barriers)
 * Usage: ./stencil N B SWEEPS */
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int N, B, NB;
static double *g;
#define G(i, j) g[(long)(i) * (N + 2) + (j)]		/* with a fixed boundary ring around it */

static void tile(int bi, int bj)			/* in-place update: uses new left/up values */
{
	for (int i = bi * B + 1; i <= (bi + 1) * B; i++)
		for (int j = bj * B + 1; j <= (bj + 1) * B; j++)
			G(i, j) = 0.25 * (G(i - 1, j) + G(i + 1, j) + G(i, j - 1) + G(i, j + 1));
}

static void init(void)
{
	memset(g, 0, sizeof(double) * (N + 2) * (N + 2));
	for (int j = 0; j < N + 2; j++) G(0, j) = 100.0;	/* a hot top edge */
}

static double checksum(void) { double s = 0; for (int i = 1; i <= N; i++) for (int j = 1; j <= N; j++) s += G(i, j); return s; }

int main(int argc, char **argv)
{
	N = argc > 1 ? atoi(argv[1]) : 2048;
	B = argc > 2 ? atoi(argv[2]) : 128;
	int S = argc > 3 ? atoi(argv[3]) : 20;
	NB = N / B;
	g = malloc(sizeof(double) * (N + 2) * (N + 2));
	char (*dep)[NB + 2] = malloc((NB + 2) * (NB + 2));	/* addresses for depend(); contents unused */

	init();
	double t0 = omp_get_wtime();
	for (int s = 0; s < S; s++)
		for (int bi = 0; bi < NB; bi++)
			for (int bj = 0; bj < NB; bj++) tile(bi, bj);
	double ts = omp_get_wtime() - t0, cs = checksum();

	init();
	t0 = omp_get_wtime();
	for (int s = 0; s < S; s++)
		for (int d = 0; d < 2 * NB - 1; d++) {		/* tiles with bi + bj = d are independent */
			#pragma omp parallel for schedule(dynamic)
			for (int bi = 0; bi < NB; bi++) {
				int bj = d - bi;
				if (bj >= 0 && bj < NB) tile(bi, bj);
			}
		}
	double tf = omp_get_wtime() - t0, cf = checksum();

	init();
	t0 = omp_get_wtime();
	#pragma omp parallel
	#pragma omp single
	for (int s = 0; s < S; s++)
		for (int bi = 0; bi < NB; bi++)
			for (int bj = 0; bj < NB; bj++) {
#ifndef BUG_MISSING_DEP
				#pragma omp task depend(inout: dep[bi + 1][bj + 1]) \
					depend(in: dep[bi][bj + 1], dep[bi + 1][bj], dep[bi + 2][bj + 1], dep[bi + 1][bj + 2])
#else
				#pragma omp task depend(inout: dep[bi + 1][bj + 1])	/* only orders a tile's own sweeps */
#endif
				tile(bi, bj);
			}
	double tt = omp_get_wtime() - t0, ct = checksum();

	printf("N=%d B=%d sweeps=%d threads=%d\n", N, B, S, omp_get_max_threads());
	printf("  serial   %8.1f ms  checksum %.10e\n", ts * 1e3, cs);
	printf("  for      %8.1f ms  checksum %.10e  %s  speedup %.2f\n", tf * 1e3, cf, cf == cs ? "same" : "DIFFERENT", ts / tf);
	printf("  tasks    %8.1f ms  checksum %.10e  %s  speedup %.2f\n", tt * 1e3, ct, ct == cs ? "same" : "DIFFERENT", ts / tt);
	return 0;
}
