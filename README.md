# Beneath the Abstraction — companion lab files

This repository holds the source files for the labs in *Beneath the Abstraction: A Hands-On Guide to Systems
Programming, with Every Lab Run on Real Machines* by Pamba Shatson Fasco.

It contains **only the files the labs ask you to create** — C, Rust, assembly, Verilog, Python, shell scripts,
Makefiles and configuration. The book itself is not included in any form: the steps, explanations and expected
output are in the chapters, and this repository is meant to be used alongside a copy of the book.

## Layout

One directory per chapter, and inside it one directory per lab:

```
ch01-bits-bytes-and-data-representation/
  README.md          the lab titles and the files in each lab
  lab01/ ... lab12/  files for each lab
  examples/          files from the chapter's sections, outside the labs
```

A path the book gives in full (for example `lab05/utf8.h` or `~/ch38/mini/dvm.c`) keeps that path inside its
chapter directory. Files the book writes to an absolute path such as `/etc/...` are under `rootfs/` in their lab.

## Requirements

The labs were run on Ubuntu 24.04 LTS on x86-64, with QEMU for other architectures. Appendix A of the book sets up the
environment and lists what each chapter needs. Only open-source tools are used.

## Chapters

| Ch | Title | Labs with files | Files |
|---:|---|---:|---:|
| 1 | [Bits, Bytes and Data Representation](ch01-bits-bytes-and-data-representation/) | 12 | 17 |
| 2 | [x86-64 Assembly and the System V ABI](ch02-x86-64-assembly-and-the-system-v-abi/) | 12 | 20 |
| 3 | [RISC-V and ARM64 Assembly](ch03-risc-v-and-arm64-assembly/) | 12 | 27 |
| 4 | [From Logic Gates to a Working CPU](ch04-from-logic-gates-to-a-working-cpu/) | 12 | 31 |
| 5 | [CPU Microarchitecture and Instruction-Level Parallelism](ch05-cpu-microarchitecture-and-instruction-level-para/) | 12 | 17 |
| 6 | [The Memory Hierarchy](ch06-the-memory-hierarchy/) | 12 | 13 |
| 7 | [C for Systems Programmers](ch07-c-for-systems-programmers/) | 12 | 25 |
| 8 | [Rust for Systems Programming](ch08-rust-for-systems-programming/) | 8 | 14 |
| 9 | [The Compilation Pipeline and Optimization](ch09-the-compilation-pipeline-and-optimization/) | 10 | 10 |
| 10 | [Linkers, Loaders and the ELF Format](ch10-linkers-loaders-and-the-elf-format/) | 11 | 19 |
| 11 | [Build Systems, Toolchains and Reproducible Builds](ch11-build-systems-toolchains-and-reproducible-builds/) | 10 | 17 |
| 12 | [Debugging at the Systems Level](ch12-debugging-at-the-systems-level/) | 10 | 11 |
| 13 | [Booting: From Power-On to PID 1](ch13-booting-from-power-on-to-pid-1/) | 7 | 9 |
| 14 | [Writing a Kernel from Scratch](ch14-writing-a-kernel-from-scratch/) | 12 | 48 |
| 15 | [Processes, Threads and CPU Scheduling](ch15-processes-threads-and-cpu-scheduling/) | 8 | 13 |
| 16 | [Virtual Memory and Paging](ch16-virtual-memory-and-paging/) | 11 | 14 |
| 17 | [Memory Allocators](ch17-memory-allocators/) | 11 | 21 |
| 18 | [System Calls and the Kernel Interface](ch18-system-calls-and-the-kernel-interface/) | 10 | 14 |
| 19 | [Linux Kernel Development](ch19-linux-kernel-development/) | 1 | 1 |
| 20 | [Device Drivers](ch20-device-drivers/) | 4 | 5 |
| 21 | [File Systems and Storage](ch21-file-systems-and-storage/) | 6 | 9 |
| 22 | [Signals, IPC and Kernel Synchronization Primitives](ch22-signals-ipc-and-kernel-synchronization-primitive/) | 12 | 16 |
| 23 | [Threads, Locks, Atomics and Memory Models](ch23-threads-locks-atomics-and-memory-models/) | 12 | 23 |
| 24 | [Lock-Free Data Structures and Safe Memory Reclamation](ch24-lock-free-data-structures-and-safe-memory-reclam/) | 11 | 22 |
| 25 | [Asynchronous I/O and Event-Driven Systems](ch25-asynchronous-i-o-and-event-driven-systems/) | 11 | 20 |
| 26 | [Parallel Computing: SIMD, OpenMP, MPI and GPUs](ch26-parallel-computing-simd-openmp-mpi-and-gpus/) | 12 | 16 |
| 27 | [Network Programming and Protocols](ch27-network-programming-and-protocols/) | 12 | 23 |
| 28 | [The Linux Network Stack and Kernel Bypass](ch28-the-linux-network-stack-and-kernel-bypass/) | 11 | 20 |
| 29 | [eBPF and Kernel Observability](ch29-ebpf-and-kernel-observability/) | 12 | 22 |
| 30 | [Virtualization and Hypervisors](ch30-virtualization-and-hypervisors/) | 9 | 13 |
| 31 | [Containers from Scratch](ch31-containers-from-scratch/) | 12 | 18 |
| 32 | [WebAssembly and Sandboxed Runtimes](ch32-webassembly-and-sandboxed-runtimes/) | 10 | 25 |
| 33 | [Storage Engines](ch33-storage-engines/) | 9 | 16 |
| 34 | [Query Processing and Transactions](ch34-query-processing-and-transactions/) | 6 | 13 |
| 35 | [Distributed Systems Foundations](ch35-distributed-systems-foundations/) | 12 | 13 |
| 36 | [Distributed Storage and Data Infrastructure](ch36-distributed-storage-and-data-infrastructure/) | 7 | 10 |
| 37 | [Building a Compiler](ch37-building-a-compiler/) | 12 | 45 |
| 38 | [Interpreters, Virtual Machines and JIT Compilation](ch38-interpreters-virtual-machines-and-jit-compilatio/) | 11 | 24 |
| 39 | [Garbage Collection and Managed Runtimes](ch39-garbage-collection-and-managed-runtimes/) | 12 | 20 |
| 40 | [Performance Engineering and Profiling](ch40-performance-engineering-and-profiling/) | 10 | 17 |
| 41 | [Systems Security and Memory-Safety Defenses](ch41-systems-security-and-memory-safety-defenses/) | 12 | 21 |
| 42 | [Testing, Fuzzing and Formal Verification](ch42-testing-fuzzing-and-formal-verification/) | 8 | 15 |
| 43 | [Embedded and Real-Time Systems](ch43-embedded-and-real-time-systems/) | 11 | 28 |
| 44 | [Tracing and Observability in Production](ch44-tracing-and-observability-in-production/) | 10 | 37 |
| 45 | [Time, Clocks and Power Management](ch45-time-clocks-and-power-management/) | 12 | 23 |

## Notes

- Where a lab builds a file up in steps, the file here is the last full version printed in the chapter. A file a
  later lab changes appears again in that lab's directory.
- Headers shared between labs, or reused from an earlier chapter (chapter 6 reuses chapter 5's `bench.h`, as the
  book says), are copied into each directory that includes them, so each lab directory stands on its own.
- Some files need libraries or SDKs that the chapter installs first (MPI, libuv, liburing, FreeRTOS, Zephyr,
  Limine, libbpf and others), and some build only with the flags or build steps the chapter gives.
- The listings were extracted from the book's source automatically. If a file differs from the book, the book is
  the reference; please open an issue.
- Downloaded third-party code, build output, disk images and other generated files are not included; the labs
  show how to fetch or produce them.

## License

The code in this repository is released under the [MIT License](LICENSE). The license covers these source files
only; the book *Beneath the Abstraction* is copyright Pamba Shatson Fasco and is not licensed here.
