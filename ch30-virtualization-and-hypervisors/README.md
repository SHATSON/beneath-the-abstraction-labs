# Chapter 30: Virtualization and Hypervisors

Source files for the labs in chapter 30 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## examples — files from the chapter's sections

- `examples/boot.sh`

## lab02 — Lab 2: emulation against hardware-assisted virtualization (Foundation)

- `lab02/bench.c`

## lab03 — Lab 3: emulated devices against virtio, counted in VM exits (Core)

- `lab03/dio.c`
- `lab03/disk.sh`
- `lab03/l2dev.sh`

## lab04 — Lab 4: a VMM in 60 lines, running 16-bit code (Foundation)

- `lab04/vmm16.c`

## lab05 — Lab 5: 64-bit long mode, with paging (Core)

- `lab05/guest64.S`
- `lab05/vmm64.c`

## lab06 — Lab 6: a serial port, emulated one register at a time (Core)

- `lab06/guest_uart.S`

## lab07 — Lab 7: an MMIO device, and what an exit costs (Core)

- `lab07/guest_mmio.S`

## lab08 — Lab 8: boot Linux in your own VMM, with a virtio console (Challenge)

- `lab08/minivmm.c`

## lab09 — Lab 9: a microVM with Firecracker (Core)

- `lab09/compare.sh`

## lab10 — Lab 10: live migration between "hosts" (Core)

- `lab10/migrate.sh`
