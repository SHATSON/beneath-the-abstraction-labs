#!/bin/sh
# bench10.sh - tc's own back end vs LLVM on tc's IR vs the C compilers on the same source
for b in fib sieve matmul collatz; do
  ../tc --emit-llvm $b.tiny > $b.ll
  clang -O2 -o $b.llvmO2 $b.ll
  clang -w -x c -Dint=long -O2 -o $b.clangO2 $b.tiny
  hyperfine -N -w 3 -m 10 --export-json $b.10.json ./$b.tcO1 ./$b.llvmO2 ./$b.gccO2 ./$b.clangO2 > /dev/null 2>&1
  python3 -c "
import json; r = json.load(open('$b.10.json'))['results']
print('$b'.ljust(8) + ''.join(('%.0f ms' % (x['median'] * 1000)).rjust(12) for x in r))"
done
