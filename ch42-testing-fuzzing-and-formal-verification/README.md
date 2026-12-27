# Chapter 42: Testing, Fuzzing and Formal Verification

Source files for the labs in chapter 42 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## lab01 — Lab 1: Line and branch coverage with gcov and lcov (Foundation)

- `lab01/ringbuf.c`
- `lab01/ringbuf.h`
- `lab01/test_ringbuf.c`

## lab02 — Lab 2: Property-based, stateful testing with Hypothesis (Foundation)

- `lab02/test_ringbuf_props.py`

## lab04 — Lab 4: Differential fuzzing with libFuzzer (Foundation)

- `lab04/b64.c`
- `lab04/fuzz_b64.c`
- `lab04/show.c`

## lab05 — Lab 5: AFL++ with seed corpora, dictionaries and CmpLog (Core)

- `lab05/reqparse.c`

## lab06 — Lab 6: Structure-aware fuzzing past a checksum (Core)

- `lab06/fuzz_pkt.c`
- `lab06/pkt.c`

## lab09 — Lab 9: Proving Lab 4’s decoders agree with CBMC (Foundation)

- `lab09/b64_harness.c`

## lab10 — Lab 10: Model-checking a lock protocol with SPIN (Core)

- `lab10/naive.pml`
- `lab10/peterson.pml`

## lab11 — Lab 11: A verified slice sum in Dafny, extracted to Go (Challenge)

- `lab11/slice.dfy`
- `lab11/slice_buggy.dfy`
