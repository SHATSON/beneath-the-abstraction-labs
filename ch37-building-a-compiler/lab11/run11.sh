#!/bin/sh
# run11.sh - every program through Cranelift: tc emits .tir, tc-cl writes an object, gcc links it
CL=tc-cl/target/release/tc-cl
for f in tests/hello tests/sums tests/loops tests/calls tests/ir1 tests/consts tests/pressure bench/fib bench/sieve bench/matmul bench/collatz; do
  ./tc $f.tiny > /tmp/x.s && gcc -o /tmp/x /tmp/x.s && /tmp/x > /tmp/x.out; ex=$?
  ./tc --emit-tir $f.tiny > /tmp/c.tir && $CL /tmp/c.tir /tmp/c.o && gcc -o /tmp/c /tmp/c.o || { echo "$f: BUILD FAILED"; continue; }
  /tmp/c > /tmp/c.out; ec=$?
  if cmp -s /tmp/x.out /tmp/c.out && [ $ex = $ec ]; then r=same; else r=DIFFERENT; fi
  printf "%-16s %s\n" $f $r
done
