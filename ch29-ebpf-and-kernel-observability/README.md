# Chapter 29: eBPF and Kernel Observability

Source files for the labs in chapter 29 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## examples — files from the chapter's sections

- `examples/boot.sh`

## lab01 — Lab 1: bpftrace one-liners (Foundation)

- `lab01/oneliners.sh`

## lab02 — Lab 2: latency histograms for disk and network I/O (Core)

- `lab02/lat.sh`

## lab03 — Lab 3: inspecting programs and maps with bpftool (Foundation)

- `lab03/inspect.sh`

## lab04 — Lab 4: a CO-RE program with libbpf that traces process execution (Core)

- `lab04/Makefile`
- `lab04/execsnoop.bpf.c`
- `lab04/execsnoop.c`
- `lab04/execsnoop.h`

## lab05 — Lab 5: uprobes on OpenSSL: reading TLS before encryption (Core)

- `lab05/sslsniff.sh`

## lab06 — Lab 6: a tc-BPF program that tags and counts traffic per application (Core)

- `lab06/tc_app.bpf.c`
- `lab06/tcapp.sh`

## lab07 — Lab 7: off-CPU analysis: where threads wait (Core)

- `lab07/blocker.c`

## lab08 — Lab 8: what the verifier refuses, and why (Foundation)

- `lab08/verif.bpf.c`
- `lab08/verif.sh`

## lab09 — Lab 9: a BPF LSM program that forbids executing from /tmp (Core)

- `lab09/lsm.sh`
- `lab09/noexec_tmp.bpf.c`

## lab10 — Lab 10: both halves in Rust with Aya (Challenge)

- `lab10/opens-ebpf/.cargo/config.toml`
- `lab10/opens-ebpf/Cargo.toml`

## lab11 — Lab 11: a continuous profiler and flame graphs (Core)

- `lab11/burn.c`
- `lab11/fold.py`
- `lab11/profiler.sh`

## lab12 — Lab 12: a runtime security monitor in the style of Falco (Challenge)

- `lab12/attacks.sh`
