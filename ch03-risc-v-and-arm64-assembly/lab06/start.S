# start.S - the first code that runs on a bare RISC-V machine.
# There is no operating system: we set up a stack, clear .bss, call main,
# then power the machine off through QEMU's "test finisher" device.
        .section .text.boot
        .globl  _start
_start:
        csrr    t0, mhartid             # which hardware thread (core) are we?
        bnez    t0, park                # only hart 0 runs the program

        la      sp, __stack_top         # symbols defined in link.ld

        la      t0, __bss_start         # C expects uninitialized globals to be zero
        la      t1, __bss_end
1:      bgeu    t0, t1, 2f
        sd      zero, 0(t0)
        addi    t0, t0, 8
        j       1b

2:      call    main

        li      t0, 0x100000            # SiFive test device on the virt machine:
        li      t1, 0x5555              # writing 0x5555 means "power off, success"
        sw      t1, 0(t0)
park:   wfi                             # wait for interrupt (sleep) forever
        j       park
