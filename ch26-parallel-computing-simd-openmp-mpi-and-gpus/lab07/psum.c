/* psum.c - a parallel sum with MPI. Rank 0 owns an array of N doubles, scatters equal blocks,
 * every rank sums its block, and MPI_Reduce combines the partial sums. Also times the
 * communication against the computation. Usage: mpirun -np P ./psum N */
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
	MPI_Init(&argc, &argv);
	int rank, size;
	MPI_Comm_rank(MPI_COMM_WORLD, &rank);
	MPI_Comm_size(MPI_COMM_WORLD, &size);
	long N = argc > 1 ? atol(argv[1]) : 1 << 24;
	long n = N / size;				/* assume P divides N */

	double *all = NULL;
	if (rank == 0) {
		all = malloc(N * sizeof(double));
		for (long i = 0; i < N; i++) all[i] = 1.0 / ((double)(i + 1) * (i + 1));	/* sum -> pi^2/6 */
	}
	double *mine = malloc(n * sizeof(double));

	MPI_Barrier(MPI_COMM_WORLD);
	double t0 = MPI_Wtime();
	MPI_Scatter(all, n, MPI_DOUBLE, mine, n, MPI_DOUBLE, 0, MPI_COMM_WORLD);
	double t1 = MPI_Wtime();
	double local = 0;
	for (long i = 0; i < n; i++) local += mine[i];
	double t2 = MPI_Wtime();
	double total = 0;
	MPI_Reduce(&local, &total, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
	double t3 = MPI_Wtime();

	if (rank == 0) {
		double serial = 0;
		double s0 = MPI_Wtime();
		for (long i = 0; i < N; i++) serial += all[i];
		double s1 = MPI_Wtime();
		printf("P=%d N=%ld  scatter %.2f ms  local sum %.2f ms  reduce %.3f ms  (serial sum %.2f ms)\n",
		       size, N, (t1 - t0) * 1e3, (t2 - t1) * 1e3, (t3 - t2) * 1e3, (s1 - s0) * 1e3);
		printf("  parallel %.17g\n  serial   %.17g\n  pi^2/6   %.17g\n", total, serial, 3.14159265358979323846 * 3.14159265358979323846 / 6);
	}
	MPI_Finalize();
	return 0;
}
