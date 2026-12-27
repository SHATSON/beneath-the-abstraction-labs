/* ocl.c - OpenCL on the CPU through PoCL: list devices, build kernels at run time, run the
 * Mandelbrot kernel of Lab 3 and a SAXPY, and time each phase with profiling events.
 * Usage: ./ocl [local_size]   (0 = let the runtime choose) */
#define CL_TARGET_OPENCL_VERSION 120
#include <CL/cl.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define CHECK(x) do { cl_int e_ = (x); if (e_ != CL_SUCCESS) { fprintf(stderr, "%s:%d: %s -> %d\n", __FILE__, __LINE__, #x, e_); exit(1); } } while (0)
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static const char *src =
"__kernel void mandel(float x0, float y0, float dx, float dy, int maxit, __global int *out)\n"
"{\n"
"	int i = get_global_id(0), j = get_global_id(1), w = get_global_size(0);\n"
"	float cx = x0 + i * dx, cy = y0 + j * dy, x = 0, y = 0;\n"
"	int it = 0;\n"
"	while (it < maxit && x * x + y * y <= 4.0f) {\n"
"		float nx = x * x - y * y + cx;\n"
"		y = 2.0f * x * y + cy;\n"
"		x = nx;\n"
"		it++;\n"
"	}\n"
"	out[j * w + i] = it;\n"
"}\n"
"__kernel void saxpy(float a, __global const float *x, __global float *y)\n"
"{\n"
"	int i = get_global_id(0);\n"
"	y[i] = a * x[i] + y[i];\n"
"}\n";

static double ev_ms(cl_event e)
{
	cl_ulong s, f;
	CHECK(clGetEventProfilingInfo(e, CL_PROFILING_COMMAND_START, sizeof s, &s, NULL));
	CHECK(clGetEventProfilingInfo(e, CL_PROFILING_COMMAND_END, sizeof f, &f, NULL));
	return (f - s) * 1e-6;
}

int main(int argc, char **argv)
{
	size_t lsz = argc > 1 ? atoi(argv[1]) : 0;
	cl_platform_id plat; cl_device_id dev; char name[256]; cl_uint cu;
	CHECK(clGetPlatformIDs(1, &plat, NULL));
	CHECK(clGetDeviceIDs(plat, CL_DEVICE_TYPE_ALL, 1, &dev, NULL));
	clGetDeviceInfo(dev, CL_DEVICE_NAME, sizeof name, name, NULL);
	clGetDeviceInfo(dev, CL_DEVICE_MAX_COMPUTE_UNITS, sizeof cu, &cu, NULL);
	printf("device: %s, %u compute units\n", name, cu);

	cl_int err;
	cl_context ctx = clCreateContext(NULL, 1, &dev, NULL, NULL, &err); CHECK(err);
	cl_command_queue q = clCreateCommandQueue(ctx, dev, CL_QUEUE_PROFILING_ENABLE, &err); CHECK(err);
	double t0 = now();
	cl_program prog = clCreateProgramWithSource(ctx, 1, &src, NULL, &err); CHECK(err);
	err = clBuildProgram(prog, 1, &dev, "-cl-std=CL1.2", NULL, NULL);
	if (err != CL_SUCCESS) {
		char log[16384];
		clGetProgramBuildInfo(prog, dev, CL_PROGRAM_BUILD_LOG, sizeof log, log, NULL);
		fprintf(stderr, "build failed:\n%s\n", log);
		return 1;
	}
	printf("clBuildProgram: %.1f ms\n", (now() - t0) * 1e3);

	/* Mandelbrot, 1024 x 768, one work-item per pixel */
	enum { W = 1024, H = 768, MAXIT = 256 };
	cl_mem out = clCreateBuffer(ctx, CL_MEM_WRITE_ONLY, sizeof(int) * W * H, NULL, &err); CHECK(err);
	cl_kernel km = clCreateKernel(prog, "mandel", &err); CHECK(err);
	float x0 = -2.0f, y0 = -1.125f, dx = 3.0f / W, dy = 2.25f / H; int maxit = MAXIT;
	CHECK(clSetKernelArg(km, 0, sizeof x0, &x0)); CHECK(clSetKernelArg(km, 1, sizeof y0, &y0));
	CHECK(clSetKernelArg(km, 2, sizeof dx, &dx)); CHECK(clSetKernelArg(km, 3, sizeof dy, &dy));
	CHECK(clSetKernelArg(km, 4, sizeof maxit, &maxit)); CHECK(clSetKernelArg(km, 5, sizeof out, &out));
	size_t gs[2] = { W, H }, ls[2] = { lsz, 1 };
	int *img = malloc(sizeof(int) * W * H);
	for (int rep = 0; rep < 4; rep++) {
		cl_event e;
		double w0 = now();
		CHECK(clEnqueueNDRangeKernel(q, km, 2, NULL, gs, lsz ? ls : NULL, 0, NULL, &e));
		CHECK(clFinish(q));
		double wall = (now() - w0) * 1e3;
		printf("mandel run %d: kernel %.1f ms, wall %.1f ms\n", rep, ev_ms(e), wall);
		clReleaseEvent(e);
	}
	CHECK(clEnqueueReadBuffer(q, out, CL_TRUE, 0, sizeof(int) * W * H, img, 0, NULL, NULL));
	long sum = 0;
	for (int i = 0; i < W * H; i++) sum += img[i];
	printf("mandel checksum %ld\n", sum);

	/* SAXPY on 2^24 floats: time the copies and the kernel separately */
	size_t N = 1 << 24;
	float *hx = malloc(sizeof(float) * N), *hy = malloc(sizeof(float) * N), a = 2.0f;
	for (size_t i = 0; i < N; i++) hx[i] = 1.0f, hy[i] = (float)(i % 7);
	cl_mem bx = clCreateBuffer(ctx, CL_MEM_READ_ONLY, sizeof(float) * N, NULL, &err); CHECK(err);
	cl_mem by = clCreateBuffer(ctx, CL_MEM_READ_WRITE, sizeof(float) * N, NULL, &err); CHECK(err);
	cl_kernel ks = clCreateKernel(prog, "saxpy", &err); CHECK(err);
	CHECK(clSetKernelArg(ks, 0, sizeof a, &a)); CHECK(clSetKernelArg(ks, 1, sizeof bx, &bx)); CHECK(clSetKernelArg(ks, 2, sizeof by, &by));
	for (int rep = 0; rep < 3; rep++) {
		cl_event e[4];
		CHECK(clEnqueueWriteBuffer(q, bx, CL_FALSE, 0, sizeof(float) * N, hx, 0, NULL, &e[0]));
		CHECK(clEnqueueWriteBuffer(q, by, CL_FALSE, 0, sizeof(float) * N, hy, 0, NULL, &e[1]));
		CHECK(clEnqueueNDRangeKernel(q, ks, 1, NULL, &N, NULL, 0, NULL, &e[2]));
		CHECK(clEnqueueReadBuffer(q, by, CL_FALSE, 0, sizeof(float) * N, hy, 0, NULL, &e[3]));
		CHECK(clFinish(q));
		double k = ev_ms(e[2]);
		printf("saxpy run %d: copy in %.1f ms, kernel %.1f ms (%.1f GB/s), copy out %.1f ms\n",
		       rep, ev_ms(e[0]) + ev_ms(e[1]), k, 12.0 * N / k / 1e6, ev_ms(e[3]));
		for (int i = 0; i < 4; i++) clReleaseEvent(e[i]);
	}
	printf("y[0..3] = %g %g %g %g\n", hy[0], hy[1], hy[2], hy[3]);
	return 0;
}
