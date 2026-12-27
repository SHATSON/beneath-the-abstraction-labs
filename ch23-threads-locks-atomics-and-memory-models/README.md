# Chapter 23: Threads, Locks, Atomics and Memory Models

Source files for the labs in chapter 23 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## lab01 — Lab 1: a data race, ThreadSanitizer, and three fixes (Foundation)

- `lab01/race.c`

## lab02 — Lab 2: a thread pool with a work queue and condition variables (Foundation)

- `lab02/pool.c`
- `lab02/pool.h`
- `lab02/pooltest.c`

## lab03 — Lab 3: create, diagnose and fix a deadlock (Foundation)

- `lab03/bank.c`

## lab04 — Lab 4: mutex, spinlock and read-write lock under contention (Core)

- `lab04/grid.sh`
- `lab04/lockbench.c`

## lab05 — Lab 5: ticket and MCS locks, fairness and scaling (Core)

- `lab05/fairlocks.c`

## lab06 — Lab 6: store-buffer reordering on x86 (Core)

- `lab06/sb.c`

## lab07 — Lab 7: the same litmus tests on ARM64, in QEMU and in herd7 (Core)

- `lab07/mp_codegen.c`

## lab08 — Lab 8: acquire and release in a message-passing pattern (Core)

- `lab08/msg.c`

## lab09 — Lab 9: exhaustive verification with GenMC (Challenge)

- `lab09/mcs.c`
- `lab09/peterson.c`
- `lab09/peterson_stress.c`

## lab10 — Lab 10: a seqlock, a stress harness, and the bugs stress cannot find (Challenge)

- `lab10/seqlock.h`
- `lab10/seqlock_genmc.c`
- `lab10/stress.c`

## lab11 — Lab 11: a barrier and a countdown latch from atomics only (Core)

- `lab11/bar_genmc.c`
- `lab11/bartest.c`
- `lab11/sync.h`

## lab12 — Lab 12: reproduce a real concurrency bug from musl's history (Challenge)

- `lab12/bisect-test.sh`
- `lab12/keymodel.c`
- `lab12/keyrace.c`
