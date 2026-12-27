# Chapter 4: From Logic Gates to a Working CPU

Source files for the labs in chapter 4 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## examples — files from the chapter's sections

- `examples/Containerfile.ch04`

## lab01 — Lab 1: Everything from NAND (Foundation)

- `lab01/nand_gates.v`
- `lab01/tb_gates.v`

## lab02 — Lab 2: Adders and the rippling carry (Foundation)

- `lab02/adders.v`
- `lab02/tb_adder.v`
- `lab02/tb_ripple.v`

## lab03 — Lab 3: Fast adders, synthesis and a formal proof (Core)

- `lab03/compare.sh`
- `lab03/kogge_stone.v`
- `lab03/top.v`

## lab04 — Lab 4: Registers, counters and the blocking-assignment trap (Foundation)

- `lab04/seq.v`
- `lab04/tb_seq.v`

## lab05 — Lab 5: The RV32I ALU, tested ten million times (Core)

- `lab05/alu.v`

## lab06 — Lab 6: A register file, proved correct (Core)

- `lab06/regfile.v`

## lab07 — Lab 7: A UART transmitter: your first state machine (Core)

- `lab07/tb_uart.v`
- `lab07/uart_tx.v`

## lab08 — Lab 8: A single-cycle RV32I processor (Core)

- `lab08/bin2hex.py`
- `lab08/cpu_single.v`
- `lab08/prog.S`
- `lab08/tb_single.v`

## lab09 — Lab 9: Running C on your processor (Core)

- `lab09/Makefile`
- `lab09/crt0.S`
- `lab09/main.c`

## lab10 — Lab 10: Passing the official RISC-V tests (Core)

- `lab10/env/riscv_test.h`
- `lab10/run_tests.sh`

## lab11 — Lab 11: Pipelining the processor (Challenge)

- `lab11/cpu_pipe.v`
- `lab11/tb_pipe.v`

## lab12 — Lab 12: Your CPU on a real FPGA (Challenge)

- `lab12/Makefile`
- `lab12/crt0.S`
- `lab12/firmware.c`
- `lab12/soc.v`
- `lab12/tb_soc.v`
