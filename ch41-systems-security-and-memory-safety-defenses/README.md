# Chapter 41: Systems Security and Memory-Safety Defenses

Source files for the labs in chapter 41 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## lab01 — Lab 1: Reading the hardening of a binary (Foundation)

- `lab01/greet.c`

## lab02 — Lab 2: Measuring ASLR (Foundation)

- `lab02/libs.c`
- `lab02/where.c`

## lab03 — Lab 3: Stack canaries, what they catch and what they cost (Foundation)

- `lab03/canary.c`
- `lab03/parse.c`

## lab04 — Lab 4: What each level of _FORTIFY_SOURCE catches (Foundation)

- `lab04/fmt.c`
- `lab04/fort.c`

## lab05 — Lab 5: AddressSanitizer, and the bugs the optimiser hides (Core)

- `lab05/bugs.c`

## lab06 — Lab 6: Undefined behaviour, UBSan and MemorySanitizer (Core)

- `lab06/ub.c`

## lab07 — Lab 7: Control-flow integrity for indirect calls (Core)

- `lab07/handlers.c`

## lab08 — Lab 8: The allocator defends itself (Core)

- `lab08/heap.c`

## lab09 — Lab 9: Coverage-guided fuzzing with libFuzzer (Challenge)

- `lab09/fuzz_tlv.c`
- `lab09/tlv.c`

## lab10 — Lab 10: Shrinking the system-call surface with seccomp (Core)

- `lab10/upper.c`

## lab11 — Lab 11: An unprivileged file-system and network sandbox with Landlock (Challenge)

- `lab11/landrun.c`
- `lab11/tests.sh`

## lab12 — Lab 12: The same bugs in a memory-safe language (Challenge)

- `lab12/dangle.rs`
- `lab12/double.rs`
- `lab12/race.rs`
- `lab12/uaf.rs`
- `lab12/uninit.rs`
