// start.S - boot at EL2 (hypervisor level), then drop to EL1 (kernel level).
        .section .text.boot
        .globl  _start
_start:
        mrs     x0, mpidr_el1           // multiprocessor ID: which core is this?
        and     x0, x0, #0xff
        cbnz    x0, park                // only core 0 continues

        ldr     x0, =__stack_el2
        mov     sp, x0
        bl      report_el               // C: prints the current exception level

        mrs     x0, CurrentEL           // already below EL2? (QEMU without
        cmp     x0, #(2 << 2)           //   virtualization=on starts at EL1)
        b.ne    el1_entry               // then there's nothing to drop from

        // --- configure what EL1 will look like, then "return" into it ---
        mov     x0, #(1 << 31)          // HCR_EL2.RW = 1: EL1 runs AArch64 (not AArch32)
        msr     hcr_el2, x0

        ldr     x0, =0x30d00800         // SCTLR_EL1: reserved-1 bits set, MMU and caches off
        msr     sctlr_el1, x0

        ldr     x0, =__stack_el1
        msr     sp_el1, x0              // EL1's stack pointer, set from above

        mov     x0, #0x3c5              // SPSR_EL2: DAIF masked, M = 0b0101 = EL1h
        msr     spsr_el2, x0            //   (EL1, using SP_EL1)
        adr     x0, el1_entry
        msr     elr_el2, x0             // where eret will jump
        eret                            // "exception return": lands at el1_entry, in EL1

el1_entry:
        bl      report_el               // same C function, now running at EL1

        // Exit QEMU through Arm semihosting: SYS_EXIT (0x18). On AArch64,
        // x1 points to a block {reason, exit code}; the reason
        // ADP_Stopped_ApplicationExit (0x20026) means a normal exit.
        mov     x0, #0x18
        adr     x1, exit_block
        hlt     #0xf000
park:
        wfe
        b       park

        .balign 8
exit_block:
        .quad   0x20026                 // reason: application exit
        .quad   0                       // exit code 0
