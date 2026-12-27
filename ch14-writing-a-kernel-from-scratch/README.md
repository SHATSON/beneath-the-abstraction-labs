# Chapter 14: Writing a Kernel from Scratch

Source files for the labs in chapter 14 of *Beneath the Abstraction*. Follow the chapter for the steps, commands and expected output; this directory holds only the files it asks you to create.

## examples — files from the chapter's sections

- `examples/Makefile`
- `examples/limine.conf`
- `examples/linker.ld`

## lab01 — Lab 1: Boot, and say something (Foundation)

- `lab01/fb.c`
- `lab01/io.h`
- `lab01/kprintf.c`
- `lab01/serial.c`
- `lab01/string.c`

## lab02 — Lab 2: GDT, IDT and exceptions with diagnostics (Core)

- `lab02/arch.h`
- `lab02/gdt.c`
- `lab02/idt.c`
- `lab02/isr.asm`

## lab03 — Lab 3: The PIC, a timer and a keyboard (Core)

- `lab03/input.c`
- `lab03/pic.c`

## lab04 — Lab 4: A physical frame allocator (Core)

- `lab04/pmm.c`
- `lab04/spinlock.h`

## lab05 — Lab 5: Four-level page tables and a higher-half kernel (Core)

- `lab05/vmm.c`
- `lab05/vmm.h`

## lab06 — Lab 6: A kernel heap (Core)

- `lab06/heap.c`

## lab07 — Lab 7: Kernel threads and a round-robin scheduler (Core)

- `lab07/sched.c`
- `lab07/sched.h`

## lab08 — Lab 8: User mode and system calls (Core)

- `lab08/hello.asm`
- `lab08/process.c`
- `lab08/process.h`
- `lab08/syscall.c`
- `lab08/user/bad.asm`

## lab09 — Lab 9: ELF programs from a ramdisk (Core)

- `lab09/elf.c`
- `lab09/hello.c`
- `lab09/initrd.c`
- `lab09/spawner.c`
- `lab09/syscall.h`
- `lab09/syscall2.c`
- `lab09/ulib.c`
- `lab09/ulib.h`
- `lab09/user.ld`
- `lab09/user/Makefile`

## lab10 — Lab 10: A VFS with an in-memory file system (Core)

- `lab10/filetest.c`
- `lab10/vfs.c`
- `lab10/vfs.h`

## lab11 — Lab 11: More CPUs and per-CPU data (Challenge)

- `lab11/smp.c`

## lab12 — Lab 12: Capstone: a shell, and a comparison with xv6 (Challenge)

- `lab12/cat.c`
- `lab12/echo.c`
- `lab12/ls.c`
- `lab12/main.c`
- `lab12/ps.c`
- `lab12/sh.c`
- `lab12/src/kernel.h`
- `lab12/wc.c`
