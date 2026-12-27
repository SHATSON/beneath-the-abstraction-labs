/* ring.c - pass a message around a ring of MPI processes, and measure point-to-point latency
 * and bandwidth between ranks 0 and 1 with a ping-pong. Usage: mpirun -np P ./ring */
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
	MPI_Init(&argc, &argv);
	int rank, size;
	MPI_Comm_rank(MPI_COMM_WORLD, &rank);
	MPI_Comm_size(MPI_COMM_WORLD, &size);
	char host[MPI_MAX_PROCESSOR_NAME]; int len;
	MPI_Get_processor_name(host, &len);

	/* 1. The ring: rank 0 starts a token; each rank adds its rank number and passes it on. */
	int token = 0, next = (rank + 1) % size, prev = (rank + size - 1) % size;
	if (rank == 0) {
		MPI_Send(&token, 1, MPI_INT, next, 0, MPI_COMM_WORLD);
		MPI_Recv(&token, 1, MPI_INT, prev, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
		printf("ring of %d processes on %s: token came back as %d (expected %d)\n", size, host, token, size * (size - 1) / 2);
	} else {
		MPI_Recv(&token, 1, MPI_INT, prev, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
		token += rank;
		MPI_Send(&token, 1, MPI_INT, next, 0, MPI_COMM_WORLD);
	}

	/* 2. Ping-pong between ranks 0 and 1 for message sizes from 8 bytes to 16 MB. */
	if (rank == 0) printf("%10s %12s %12s\n", "bytes", "latency us", "GB/s");
	char *buf = malloc(16 << 20);
	for (long n = 8; n <= (16 << 20); n *= 8) {
		int reps = n < 65536 ? 10000 : 100;
		MPI_Barrier(MPI_COMM_WORLD);
		double t0 = MPI_Wtime();
		for (int r = 0; r < reps; r++) {
			if (rank == 0) {
				MPI_Send(buf, n, MPI_CHAR, 1, 1, MPI_COMM_WORLD);
				MPI_Recv(buf, n, MPI_CHAR, 1, 1, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
			} else if (rank == 1) {
				MPI_Recv(buf, n, MPI_CHAR, 0, 1, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
				MPI_Send(buf, n, MPI_CHAR, 0, 1, MPI_COMM_WORLD);
			}
		}
		double half_rtt = (MPI_Wtime() - t0) / reps / 2;	/* one-way time */
		if (rank == 0) printf("%10ld %12.2f %12.2f\n", n, half_rtt * 1e6, n / half_rtt / 1e9);
	}
	free(buf);
	MPI_Finalize();
	return 0;
}
