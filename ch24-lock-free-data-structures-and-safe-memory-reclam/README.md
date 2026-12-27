# Chapter 24: Lock-Free Data Structures and Safe Memory Reclamation

Source files for the labs in chapter 24 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## lab01 — Lab 1: a Treiber stack and the ABA problem (Foundation)

- `lab01/treiber.c`

## lab02 — Lab 2: fixing ABA with tagged pointers (Foundation)

- `lab02/tagged.c`

## lab03 — Lab 3: the Michael-Scott lock-free queue (Core)

- `lab03/msq.h`
- `lab03/qtest.c`

## lab04 — Lab 4: hazard pointers for safe memory reclamation (Core)

- `lab04/hp.h`

## lab05 — Lab 5: epoch-based reclamation, and a comparison with hazard pointers (Core)

- `lab05/ebr.h`
- `lab05/qtest.c`

## lab06 — Lab 6: read-mostly data with userspace RCU (Core)

- `lab06/rcucfg.c`

## lab07 — Lab 7: lock-free against locked, and what "lock-free" actually buys (Core)

- `lab07/bench.c`

## lab08 — Lab 8: checking linearizability from recorded histories (Core)

- `lab08/history.c`

## lab10 — Lab 10: a lock-free hash map with open addressing (Core)

- `lab10/bench.c`
- `lab10/lfhash.h`
- `lab10/race.c`
- `lab10/window.c`

## lab11 — Lab 11: a Chase-Lev deque and a work-stealing scheduler (Challenge)

- `lab11/deque.h`
- `lab11/dqrace.c`
- `lab11/fib.c`
- `lab11/wsfib.c`

## lab12 — Lab 12: a lock-free skip list against a locked balanced tree (Challenge)

- `lab12/bench.c`
- `lab12/skiplist.h`
- `lab12/slrace.c`
- `lab12/sltest.c`
