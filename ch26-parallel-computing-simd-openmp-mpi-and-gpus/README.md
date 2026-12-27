# Chapter 26: Parallel Computing: SIMD, OpenMP, MPI and GPUs

Source files for the labs in chapter 26 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## lab01 — Lab 1: a dot product with SSE, AVX2 and AVX-512 intrinsics (Foundation)

- `lab01/dot.c`
- `lab01/lat.c`

## lab02 — Lab 2: the same kernel with Highway, for every target at once (Foundation)

- `lab02/hwydot.cc`

## lab03 — Lab 3: SPMD on SIMD with ISPC, against hand-written intrinsics (Core)

- `lab03/kernels.ispc`
- `lab03/main.c`

## lab04 — Lab 4: OpenMP loops, scheduling and a data race (Foundation)

- `lab04/sched.c`

## lab05 — Lab 5: strong and weak scaling, and fitting Amdahl's law (Core)

- `lab05/scale.c`

## lab06 — Lab 6: a stencil with OpenMP task dependencies (Core)

- `lab06/stencil.c`

## lab07 — Lab 7: MPI point-to-point, a ring, a parallel sum and a deadlock (Foundation)

- `lab07/psum.c`
- `lab07/ring.c`
- `lab07/swap.c`

## lab08 — Lab 8: distributed matrix multiplication with MPI (Core)

- `lab08/mm.c`

## lab09 — Lab 9: OpenCL kernels on a CPU with PoCL (Core)

- `lab09/ocl.c`

## lab10 — Lab 10: SYCL with AdaptiveCpp (Core)

- `lab10/sycl.cpp`

## lab11 — Lab 11: a roofline for this machine (Challenge)

- `lab11/roof.c`

## lab12 — Lab 12: an n-body simulation with SIMD, threads and MPI (Challenge)

- `lab12/nbody.c`
