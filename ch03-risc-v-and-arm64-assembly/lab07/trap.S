# trap.S - machine-mode trap entry: save registers, call C, restore, mret.
        .text
        .align  4                       # mtvec needs a 4-byte-aligned address
        .globl  trap_entry
trap_entry:
        addi    sp, sp, -128            # room for the 16 caller-saved registers
        sd      ra,   0(sp)
        sd      t0,   8(sp)
        sd      t1,  16(sp)
        sd      t2,  24(sp)
        sd      t3,  32(sp)
        sd      t4,  40(sp)
        sd      t5,  48(sp)
        sd      t6,  56(sp)
        sd      a0,  64(sp)
        sd      a1,  72(sp)
        sd      a2,  80(sp)
        sd      a3,  88(sp)
        sd      a4,  96(sp)
        sd      a5, 104(sp)
        sd      a6, 112(sp)
        sd      a7, 120(sp)

        csrr    a0, mcause              # why we trapped
        csrr    a1, mepc                # where: the instruction that trapped
        csrr    a2, mtval               # extra detail: bad address or instruction bits
        call    trap_handler            # C returns the address to resume at
        csrw    mepc, a0

        ld      ra,   0(sp)
        ld      t0,   8(sp)
        ld      t1,  16(sp)
        ld      t2,  24(sp)
        ld      t3,  32(sp)
        ld      t4,  40(sp)
        ld      t5,  48(sp)
        ld      t6,  56(sp)
        ld      a0,  64(sp)
        ld      a1,  72(sp)
        ld      a2,  80(sp)
        ld      a3,  88(sp)
        ld      a4,  96(sp)
        ld      a5, 104(sp)
        ld      a6, 112(sp)
        ld      a7, 120(sp)
        addi    sp, sp, 128
        mret                            # jump to mepc, restore the previous mode
