# Chapter 39: Garbage Collection and Managed Runtimes

Source files for the labs in chapter 39 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## lab01 — Lab 1: The tiny runtime, and reference counting (Foundation)

- `lab01/rc.c`
- `lab01/rt.c`
- `lab01/rt.h`
- `lab01/work.c`

## lab02 — Lab 2: A cycle collector by trial deletion (Core)

- `lab02/rccycle.c`

## lab03 — Lab 3: A precise mark-sweep collector (Foundation)

- `lab03/ms.c`

## lab04 — Lab 4: A semi-space copying collector with Cheney’s algorithm (Core)

- `lab04/copy.c`

## lab05 — Lab 5: Generations, a write barrier and a remembered set (Core)

- `lab05/gen.c`

## lab06 — Lab 6: Boehm GC, a conservative collector for C (Foundation)

- `lab06/bgc.c`

## lab07 — Lab 7: Incremental tri-colour marking (Challenge)

- `lab07/inc.c`

## lab08 — Lab 8: OpenJDK’s collectors, from GC logs (Core)

- `lab08/GcBench.java`
- `lab08/pauses.py`
- `lab08/run.sh`

## lab09 — Lab 9: Tuning Go’s collector with GOGC and GOMEMLIMIT (Core)

- `lab09/main.go`
- `lab09/run.sh`

## lab10 — Lab 10: Plugging MMTk into the tiny runtime (Challenge)

- `lab10/run.sh`

## lab11 — Lab 11: Mark-compact against mark-sweep: fragmentation (Core)

- `lab11/mc.c`
- `lab11/msheap.c`

## lab12 — Lab 12: A stress harness that checks the heap after every collection (Challenge)

- `lab12/stress.c`
- `lab12/stress.sh`
