// env/riscv_test.h - a minimal riscv-tests environment for our simulated SoC.
// The official "p" environment sets up CSRs, trap vectors and a tohost mailbox for a
// full machine. Our core has no CSRs, so these macros do only what the tests need:
// start at _start, and report pass/fail by writing to the EXIT device.
#ifndef BTA_RISCV_TEST_H
#define BTA_RISCV_TEST_H

#define RVTEST_RV32U .macro init; .endm
#define RVTEST_RV64U .macro init; .endm
#define TESTNUM gp

#define RVTEST_CODE_BEGIN       \
        .section .text.start;   \
        .globl _start;          \
_start:                         \
        init;

#define RVTEST_CODE_END unimp

#define RVTEST_PASS             \
        li   t0, 0x10000000;    \
        li   t1, 1;             \
        sw   t1, 0(t0);         \
1:      j    1b;

#define RVTEST_FAIL             \
        li   t0, 0x10000000;    \
1:      beqz TESTNUM, 1b;       \
        slli TESTNUM, TESTNUM, 1; \
        ori  TESTNUM, TESTNUM, 1; \
        sw   TESTNUM, 0(t0);    \
1:      j    1b;

#define EXTRA_DATA
#define RVTEST_DATA_BEGIN .align 4; .global begin_signature; begin_signature:
#define RVTEST_DATA_END   .align 4; .global end_signature; end_signature:
#endif
