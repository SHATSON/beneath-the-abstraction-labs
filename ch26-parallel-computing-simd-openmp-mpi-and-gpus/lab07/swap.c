/* swap.c - two ranks exchange n doubles. The naive version has both ranks call MPI_Send first.
 * Usage: mpirun -np 2 ./swap n [fixed] */
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
	MPI_Init(&argc, &argv);
	int rank;
	MPI_Comm_rank(MPI_COMM_WORLD, &rank);
	long n = atol(argv[1]);
	int fixed = argc > 2;
	double *out = calloc(n, sizeof(double)), *in = calloc(n, sizeof(double));
	int other = 1 - rank;
	if (!fixed) {
		MPI_Send(out, n, MPI_DOUBLE, other, 0, MPI_COMM_WORLD);	/* both ranks send first ... */
		MPI_Recv(in, n, MPI_DOUBLE, other, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
	} else
		MPI_Sendrecv(out, n, MPI_DOUBLE, other, 0, in, n, MPI_DOUBLE, other, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
	if (rank == 0) printf("exchanged %ld doubles (%ld bytes)%s\n", n, n * 8, fixed ? " with MPI_Sendrecv" : "");
	MPI_Finalize();
	return 0;
}
