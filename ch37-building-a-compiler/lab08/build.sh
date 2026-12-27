#!/bin/sh
# build.sh - every benchmark with five compilers: tc's stack machine, tc -O0 and -O1, gcc -O0 and -O2
for b in fib sieve matmul collatz; do
  ../tc --stack $b.tiny > $b.stack.s && gcc -o $b.stack $b.stack.s
  ../tc -O0 $b.tiny > $b.O0.s && gcc -o $b.tcO0 $b.O0.s
  ../tc -O1 $b.tiny > $b.O1.s && gcc -o $b.tcO1 $b.O1.s
  gcc -w -x c -Dint=long -O0 -o $b.gccO0 $b.tiny
  gcc -w -x c -Dint=long -O2 -o $b.gccO2 $b.tiny
  for v in stack tcO0 tcO1 gccO0 gccO2; do printf "%-8s %-6s %s\n" $b $v "$(./$b.$v)"; done
done
