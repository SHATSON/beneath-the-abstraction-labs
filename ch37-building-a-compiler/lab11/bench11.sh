#!/bin/sh
# bench11.sh - three back ends on the same optimised Tiny IR: tc's own, Cranelift, LLVM
CL=../tc-cl/target/release/tc-cl
for b in fib sieve matmul collatz; do
  ../tc --emit-tir $b.tiny > $b.tir && $CL $b.tir $b.o && gcc -o $b.cl $b.o
  hyperfine -N -w 3 -m 10 --export-json $b.11.json ./$b.tcO1 ./$b.cl ./$b.llvmO2 > /dev/null 2>&1
  python3 -c "
import json; r = json.load(open('$b.11.json'))['results']
print('$b'.ljust(8) + ''.join(('%.0f ms' % (x['median'] * 1000)).rjust(12) for x in r))"
done
