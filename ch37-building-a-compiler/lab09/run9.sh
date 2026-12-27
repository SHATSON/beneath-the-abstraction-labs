#!/bin/sh
# run9.sh - every test and benchmark compiled for RISC-V, run under QEMU, compared with the x86-64 build
for f in tests/hello tests/sums tests/loops tests/calls tests/ir1 tests/consts tests/pressure bench/fib bench/sieve bench/matmul bench/collatz; do
  ./tc $f.tiny > /tmp/x.s && gcc -o /tmp/x /tmp/x.s && /tmp/x > /tmp/x.out; ex=$?
  ./tc --target=riscv64 $f.tiny > /tmp/r.s && riscv64-linux-gnu-gcc -o /tmp/r /tmp/r.s && \
    qemu-riscv64 -L /usr/riscv64-linux-gnu /tmp/r > /tmp/r.out; er=$?
  if cmp -s /tmp/x.out /tmp/r.out && [ $ex = $er ]; then s=same; else s=DIFFERENT; fi
  printf "%-16s x86-64 exit %3d, riscv64 exit %3d, output %s\n" $f $ex $er $s
done
