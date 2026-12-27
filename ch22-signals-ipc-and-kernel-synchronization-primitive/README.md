# Chapter 22: Signals, IPC and Kernel Synchronization Primitives

Source files for the labs in chapter 22 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## lab01 — Lab 1: A signal handler that calls malloc, and a correct one (Foundation)

- `lab01/safe.c`
- `lab01/unsafe.c`

## lab02 — Lab 2: sigaction, signal masks and sigwaitinfo (Foundation)

- `lab02/sigs.c`

## lab03 — Lab 3: a shell pipeline from pipe, fork, dup2 and exec (Foundation)

- `lab03/pipeline.c`

## lab04 — Lab 4: passing file descriptors with SCM_RIGHTS (Core)

- `lab04/fdpass.c`

## lab05 — Lab 5: benchmarking pipe, socket, message queue and shared memory (Core)

- `lab05/ipcbench.c`

## lab06 — Lab 6: a shared-memory ring buffer between two programs (Core)

- `lab06/ring.c`

## lab07 — Lab 7: a mutex on raw futex system calls (Challenge)

- `lab07/fmutex.c`

## lab08 — Lab 8: a condition variable and a semaphore from futexes (Challenge)

- `lab08/fsync.c`

## lab09 — Lab 9: flock, fcntl and OFD locks, and their pitfalls (Core)

- `lab09/locks.c`

## lab10 — Lab 10: a D-Bus service and client with sd-bus (Core)

- `lab10/counter.c`
- `lab10/counterd.c`
- `lab10/run.sh`

## lab11 — Lab 11: a mini job-control shell (Challenge)

- `lab11/jsh.c`

## lab12 — Lab 12: a publish/subscribe broker with epoll (Challenge)

- `lab12/broker.c`
- `lab12/pubsub.c`
