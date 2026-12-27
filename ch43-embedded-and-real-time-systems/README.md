# Chapter 43: Embedded and Real-Time Systems

Source files for the labs in chapter 43 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## lab01 — Lab 1: Blink an LED by writing registers (Foundation)

- `lab01/blink.c`

## lab02 — Lab 2: A startup file and linker script from scratch (Foundation)

- `lab02/main.c`
- `lab02/startup.c`
- `lab02/uart.h`

## lab03 — Lab 3: Interrupts, priorities and the NVIC (Foundation)

- `lab03/main.c`
- `lab03/nvic.h`

## lab04 — Lab 4: UART, SPI and I²C with an emulated sensor and display (Foundation)

- `lab04/drivers.c`
- `lab04/main.c`
- `lab04/periph.h`
- `lab04/run.sh`

## lab05 — Lab 5: DMA for UART transfers, and what it costs the CPU (Core)

- `lab05/main.c`
- `lab05/startup.c`

## lab06 — Lab 6: A multi-task FreeRTOS application (Core)

- `lab06/FreeRTOSConfig.h`
- `lab06/main.c`

## lab07 — Lab 7: A Zephyr application with a device tree, drivers and a shell (Core)

- `lab07/main.c`
- `lab07/run.sh`

## lab08 — Lab 8: Async embedded Rust with Embassy (Core)

- `lab08/.cargo/config.toml`
- `lab08/build.rs`

## lab09 — Lab 9: Rate-monotonic analysis, checked against a running RTOS (Core)

- `lab09/main.c`
- `lab09/rta.py`

## lab11 — Lab 11: A minimal preemptive RTOS kernel (Challenge)

- `lab11/kernel.c`
- `lab11/kernel.h`
- `lab11/main.c`

## lab12 — Lab 12: A sensor node with sleep and a firmware update path (Challenge)

- `lab12/app.c`
- `lab12/boot.c`
- `lab12/build.sh`
- `lab12/common.h`
- `lab12/session.py`
