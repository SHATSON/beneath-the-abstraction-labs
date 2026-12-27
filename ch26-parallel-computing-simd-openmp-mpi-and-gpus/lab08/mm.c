/* mm.c - distributed C = A * B with MPI, A, B, C all N x N, block-row distribution.
 * Each rank owns n = N/P rows of A, of B and of C. Two algorithms:
 *   allgather: every rank gathers all of B (P * n * N doubles), then multiplies locally
 *   ring:      B's row blocks travel around a ring; in step k a rank multiplies its A columns that
 *              match the B block it currently holds, while the next block is already in flight
 * Usage: mpirun -np P ./mm N */
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef USE_BLAS
#include <cblas.h>
#endif

static int N, n, P, rank;
static MPI_Request *progress_rq;	/* if set, gemm_block pokes MPI after every row of C */

/* C[n x N] += A[n x ?] (columns k0..k0+n-1) * Bblk[n x N]; i-k-j order so the inner loop vectorizes */
static void gemm_block(const double *A, const double *Bblk, double *C, int k0)
{
#ifdef USE_BLAS
	cblas_dgemm(CblasRowMajor, CblasNoTrans, CblasNoTrans, n, N, n, 1.0, A + k0, N, Bblk, N, 1.0, C, N);
	return;
#endif
	for (int i = 0; i < n; i++) {
		for (int k = 0; k < n; k++) {
			double a = A[(long)i * N + k0 + k];
			const double *b = Bblk + (long)k * N;
			double *c = C + (long)i * N;
			for (int j = 0; j < N; j++) c[j] += a * b[j];
		}
#ifdef POKE
		if (progress_rq) { int done; MPI_Testall(2, progress_rq, &done, MPI_STATUSES_IGNORE); if (done) progress_rq = NULL; }
#endif
	}
}

static double aval(long i, long j) { return (double)((i * 7 + j * 3) % 11) - 5; }
static double bval(long i, long j) { return (double)((i * 5 + j * 2) % 13) - 6; }

int main(int argc, char **argv)
{
	MPI_Init(&argc, &argv);
	MPI_Comm_rank(MPI_COMM_WORLD, &rank);
	MPI_Comm_size(MPI_COMM_WORLD, &P);
	N = argc > 1 ? atoi(argv[1]) : 2048;
	n = N / P;
	long r0 = (long)rank * n;
	double *A = malloc(sizeof(double) * n * N), *B = malloc(sizeof(double) * n * N);
	double *C = malloc(sizeof(double) * n * N), *Ball = malloc(sizeof(double) * (long)N * N);
	double *buf[2] = { malloc(sizeof(double) * n * N), malloc(sizeof(double) * n * N) };
	for (long i = 0; i < n; i++)
		for (long j = 0; j < N; j++) A[i * N + j] = aval(r0 + i, j), B[i * N + j] = bval(r0 + i, j);

	/* 1. allgather B, then one local multiply */
	memset(C, 0, sizeof(double) * n * N);
	MPI_Barrier(MPI_COMM_WORLD);
	double t0 = MPI_Wtime();
	MPI_Allgather(B, n * N, MPI_DOUBLE, Ball, n * N, MPI_DOUBLE, MPI_COMM_WORLD);
	double t1 = MPI_Wtime();
	for (int b = 0; b < P; b++) gemm_block(A, Ball + (long)b * n * N, C, b * n);
	double t2 = MPI_Wtime();
	double chk = 0, tot;
	for (long i = 0; i < (long)n * N; i++) chk += C[i] * (((r0 * N + i) % 17) + 1);	/* weight by global index */
	MPI_Reduce(&chk, &tot, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
	if (rank == 0) printf("allgather: comm %7.1f ms  compute %7.1f ms  total %7.1f ms  %5.2f GFLOP/s  check %.0f\n",
			      (t1 - t0) * 1e3, (t2 - t1) * 1e3, (t2 - t0) * 1e3, 2.0 * N * N * N / (t2 - t0) / 1e9, tot);

	/* 2. ring: block b of B starts at rank b and moves to rank - 1 each step */
	memset(C, 0, sizeof(double) * n * N);
	memcpy(buf[0], B, sizeof(double) * n * N);
	int up = (rank + 1) % P, down = (rank + P - 1) % P;
	double wait = 0;
	MPI_Barrier(MPI_COMM_WORLD);
	t0 = MPI_Wtime();
	for (int s = 0; s < P; s++) {
		int cur = s & 1, owner = (rank + s) % P;	/* whose block we hold now */
		MPI_Request rq[2];
		if (s < P - 1) {
			MPI_Irecv(buf[!cur], n * N, MPI_DOUBLE, up, 0, MPI_COMM_WORLD, &rq[0]);
			MPI_Isend(buf[cur], n * N, MPI_DOUBLE, down, 0, MPI_COMM_WORLD, &rq[1]);
		}
		progress_rq = s < P - 1 ? rq : NULL;
		gemm_block(A, buf[cur], C, owner * n);	/* overlaps with the transfer above */
		if (s < P - 1) {
			double w0 = MPI_Wtime();
			MPI_Waitall(2, rq, MPI_STATUSES_IGNORE);
			wait += MPI_Wtime() - w0;
		}
	}
	t2 = MPI_Wtime();
	chk = 0;
	for (long i = 0; i < (long)n * N; i++) chk += C[i] * (((r0 * N + i) % 17) + 1);	/* weight by global index */
	MPI_Reduce(&chk, &tot, 1, MPI_DOUBLE, MPI_SUM, 0, MPI_COMM_WORLD);
	if (rank == 0) printf("ring:      wait %7.1f ms                     total %7.1f ms  %5.2f GFLOP/s  check %.0f\n",
			      wait * 1e3, (t2 - t0) * 1e3, 2.0 * N * N * N / (t2 - t0) / 1e9, tot);
	MPI_Finalize();
	return 0;
}
