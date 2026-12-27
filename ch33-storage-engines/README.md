# Chapter 33: Storage Engines

Source files for the labs in chapter 33 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## lab01 — Lab 1: walk SQLite’s B-tree by hand (Foundation)

- `lab01/run.sh`

## lab02 — Lab 2: YCSB on SQLite, LMDB, RocksDB and WiredTiger (Core)

- `lab02/run.sh`
- `lab02/ycsb.c`

## lab03 — Lab 3: tune RocksDB compaction and watch the amplification (Core)

- `lab03/run.sh`

## lab04 — Lab 4: a slotted page for variable-length records (Foundation)

- `lab04/slotted.h`
- `lab04/test.c`

## lab05 — Lab 5: a buffer pool with LRU, CLOCK and LRU-2 (Core)

- `lab05/bench.c`
- `lab05/bufpool.h`

## lab06 — Lab 6: a disk-based B+ tree (Challenge)

- `lab06/bench.c`
- `lab06/btree.h`
- `lab06/run.sh`
- `lab06/test.c`

## lab07 — Lab 7: a write-ahead log, replayed after simulated crashes (Core)

- `lab07/run.sh`

## lab10 — Lab 10: ARIES recovery with fuzzy checkpoints (Challenge)

- `lab10/run.sh`

## lab11 — Lab 11: mmap versus a buffer pool on data larger than memory (Core)

- `lab11/access.c`
- `lab11/run.sh`
