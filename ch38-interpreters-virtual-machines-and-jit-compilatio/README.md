# Chapter 38: Interpreters, Virtual Machines and JIT Compilation

Source files for the labs in chapter 38 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## lab01 — Lab 1: A tree-walking interpreter (Foundation)

- `lab01/front.c`
- `lab01/front.h`
- `lab01/tree.c`

## lab02 — Lab 2: A bytecode format and a compiler to it (Foundation)

- `lab02/bc.h`
- `lab02/bcio.c`
- `lab02/compile.c`
- `lab02/minic.c`

## lab03 — Lab 3: A stack VM, then a register VM (Core)

- `lab03/rvm.c`
- `lab03/svm.c`

## lab04 — Lab 4: Switch dispatch, computed goto and threaded code (Core)

- `lab04/dvm.c`

## lab05 — Lab 5: CPython’s bytecode, specialisation and tracing (Core)

- `lab05/Python/bytecodes.c`
- `lab05/Python/generated_cases.c.h`
- `lab05/dis1.py`
- `lab05/respec.py`
- `lab05/trace1.py`
- `lab05/trace2.py`

## lab06 — Lab 6: Lua’s register VM, and LuaJIT’s traces (Core)

- `lab06/ljumptab.h`

## lab07 — Lab 7: Objects, shapes and inline caches (Core)

- `lab07/ovm.c`

## lab08 — Lab 8: Executable memory and machine code at run time (Core)

- `lab08/exec.c`
- `lab08/tjit.c`

## lab09 — Lab 9: A method JIT with DynASM (Challenge)

- `lab09/mjit.dasc`

## lab10 — Lab 10: A Cranelift back end for the bytecode (Challenge)

- `lab10/Cargo.toml`

## lab12 — Lab 12: Brainfuck, from interpreter to JIT (Challenge)

- `lab12/bf.dasc`
- `lab12/bf2c.py`
