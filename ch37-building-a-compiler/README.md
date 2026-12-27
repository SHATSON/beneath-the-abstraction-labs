# Chapter 37: Building a Compiler

Source files for the labs in chapter 37 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## lab01 — Lab 1: a lexer with good error positions (Foundation)

- `lab01/hello.tiny`
- `lab01/lex.c`
- `lab01/lex.h`
- `lab01/tokens.c`

## lab02 — Lab 2: a recursive-descent parser with Pratt expressions (Foundation)

- `lab02/ast.h`
- `lab02/astdump.c`
- `lab02/parse.c`
- `lab02/type.c`

## lab03 — Lab 3: a type checker with scopes and helpful diagnostics (Foundation)

- `lab03/check.c`
- `lab03/sema.c`
- `lab03/sema.h`

## lab04 — Lab 4: x86-64 from the syntax tree with a stack machine (Core)

- `lab04/gen_stack.c`
- `lab04/tc.c`

## lab05 — Lab 5: functions, locals and the System V calling convention (Core)

- `lab05/gen_stack.c`

## lab06 — Lab 6: lowering the tree to a three-address IR (Core)

- `lab06/ir.h`
- `lab06/irdump.c`
- `lab06/irutil.c`
- `lab06/lower.c`

## lab07 — Lab 7: SSA form, constant propagation and dead-code elimination (Core)

- `lab07/opt.c`
- `lab07/run7.sh`
- `lab07/ssa.c`

## lab08 — Lab 8: linear-scan register allocation and an x86-64 back end (Core)

- `lab08/bench.sh`
- `lab08/bench/collatz.tiny`
- `lab08/bench/fib.tiny`
- `lab08/bench/matmul.tiny`
- `lab08/bench/sieve.tiny`
- `lab08/build.sh`
- `lab08/gen_x86.c`
- `lab08/regalloc.c`
- `lab08/regalloc.h`
- `lab08/tc.c`

## lab09 — Lab 9: retargeting the back end to RISC-V (Challenge)

- `lab09/gen_rv.c`
- `lab09/run9.sh`
- `lab09/tc.c`

## lab10 — Lab 10: Emit LLVM IR and let LLVM’s optimiser loose (Challenge)

- `lab10/bench10.sh`
- `lab10/gen_llvm.c`
- `lab10/run10.sh`

## lab11 — Lab 11: A Cranelift back end, and what each back end costs (Challenge)

- `lab11/bench11.sh`
- `lab11/gen_tir.c`
- `lab11/run11.sh`
- `lab11/tc-cl/src/main.rs`

## lab12 — Lab 12: Test tc against GCC, then compile a real program (Challenge)

- `lab12/backends.sh`
- `lab12/cmp.sh`
- `lab12/lex.tiny`
- `lab12/tests/phifold.tiny`
