/* nbody.c - all-pairs gravitational n-body, single precision, three levels of parallelism:
 *   SIMD:    the inner loop over j is vectorized (#pragma omp simd, structure of arrays)
 *   threads: the outer loop over i is split across OpenMP threads
 *   MPI:     each rank owns N/P bodies and gathers every body's position each step
 * Usage: mpirun -np P ./nbody N STEPS [aos]     (OMP_NUM_THREADS sets threads per rank) */
#include <math.h>
#include <mpi.h>
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EPS2 1e-4f
#define DT 1e-3f

typedef struct { float x, y, z, m; } body;	/* array of structures, for comparison */

/* accelerations on bodies [i0, i0+n) from all N bodies, structure of arrays */
static void accel_soa(int i0, int n, int N, const float *x, const float *y, const float *z, const float *m,
		      float *ax, float *ay, float *az)
{
	#pragma omp parallel for schedule(static)
	for (int i = 0; i < n; i++) {
		float xi = x[i0 + i], yi = y[i0 + i], zi = z[i0 + i], sx = 0, sy = 0, sz = 0;
		#pragma omp simd reduction(+:sx, sy, sz)
		for (int j = 0; j < N; j++) {
			float dx = x[j] - xi, dy = y[j] - yi, dz = z[j] - zi;
			float r2 = dx * dx + dy * dy + dz * dz + EPS2;
			float inv = 1.0f / sqrtf(r2);
			float s = m[j] * inv * inv * inv;
			sx += s * dx; sy += s * dy; sz += s * dz;
		}
		ax[i] = sx; ay[i] = sy; az[i] = sz;
	}
}

/* the same with an array of structures and no simd pragma */
static void accel_aos(int i0, int n, int N, const body *b, float *ax, float *ay, float *az)
{
	#pragma omp parallel for schedule(static)
	for (int i = 0; i < n; i++) {
		body bi = b[i0 + i];
		float sx = 0, sy = 0, sz = 0;
		for (int j = 0; j < N; j++) {
			float dx = b[j].x - bi.x, dy = b[j].y - bi.y, dz = b[j].z - bi.z;
			float r2 = dx * dx + dy * dy + dz * dz + EPS2;
			float inv = 1.0f / sqrtf(r2);
			float s = b[j].m * inv * inv * inv;
			sx += s * dx; sy += s * dy; sz += s * dz;
		}
		ax[i] = sx; ay[i] = sy; az[i] = sz;
	}
}

int main(int argc, char **argv)
{
	MPI_Init(&argc, &argv);
	int rank, P;
	MPI_Comm_rank(MPI_COMM_WORLD, &rank);
	MPI_Comm_size(MPI_COMM_WORLD, &P);
	int N = argc > 1 ? atoi(argv[1]) : 16384, steps = argc > 2 ? atoi(argv[2]) : 10;
	int aos = argc > 3 && !strcmp(argv[3], "aos");
	int n = N / P, i0 = rank * n;			/* assume P divides N */

	float *x = malloc(N * sizeof(float)), *y = malloc(N * sizeof(float)), *z = malloc(N * sizeof(float)), *m = malloc(N * sizeof(float));
	body *b = malloc(N * sizeof(body));
	float *vx = calloc(n, sizeof(float)), *vy = calloc(n, sizeof(float)), *vz = calloc(n, sizeof(float));
	float *ax = malloc(n * sizeof(float)), *ay = malloc(n * sizeof(float)), *az = malloc(n * sizeof(float));
	srand(42);					/* every rank builds the same initial state */
	for (int i = 0; i < N; i++) {
		x[i] = rand() / (float)RAND_MAX - 0.5f; y[i] = rand() / (float)RAND_MAX - 0.5f;
		z[i] = rand() / (float)RAND_MAX - 0.5f; m[i] = 1.0f / N;
	}

	double tcomp = 0, tcomm = 0;
	MPI_Barrier(MPI_COMM_WORLD);
	double t0 = MPI_Wtime();
	for (int s = 0; s < steps; s++) {
		double c0 = MPI_Wtime();
		if (aos) {
			for (int i = 0; i < N; i++) b[i] = (body){ x[i], y[i], z[i], m[i] };	/* repack (not timed separately) */
			accel_aos(i0, n, N, b, ax, ay, az);
		} else
			accel_soa(i0, n, N, x, y, z, m, ax, ay, az);
		for (int i = 0; i < n; i++) {		/* leapfrog-style update of my bodies */
			vx[i] += DT * ax[i]; vy[i] += DT * ay[i]; vz[i] += DT * az[i];
			x[i0 + i] += DT * vx[i]; y[i0 + i] += DT * vy[i]; z[i0 + i] += DT * vz[i];
		}
		double c1 = MPI_Wtime();
		/* share my updated positions with everyone (in place: my block is already in the array) */
		MPI_Allgather(MPI_IN_PLACE, 0, MPI_FLOAT, x, n, MPI_FLOAT, MPI_COMM_WORLD);
		MPI_Allgather(MPI_IN_PLACE, 0, MPI_FLOAT, y, n, MPI_FLOAT, MPI_COMM_WORLD);
		MPI_Allgather(MPI_IN_PLACE, 0, MPI_FLOAT, z, n, MPI_FLOAT, MPI_COMM_WORLD);
		double c2 = MPI_Wtime();
		tcomp += c1 - c0; tcomm += c2 - c1;
	}
	double t = MPI_Wtime() - t0;
	if (rank == 0) {
		double inter = (double)N * N * steps;
		double cx = 0, cy = 0, cz = 0;
		for (int i = 0; i < N; i++) cx += x[i] * m[i], cy += y[i] * m[i], cz += z[i] * m[i];
		printf("N=%d steps=%d P=%d threads=%d %s: %.3f s  %.2f G interactions/s  (compute %.3f s, comm %.4f s)\n",
		       N, steps, P, omp_get_max_threads(), aos ? "AoS" : "SoA+simd", t, inter / t / 1e9, tcomp, tcomm);
		printf("  centre of mass %.7f %.7f %.7f   x[0..1] %.7f %.7f\n", cx, cy, cz, x[0], x[1]);
	}
	MPI_Finalize();
	return 0;
}
