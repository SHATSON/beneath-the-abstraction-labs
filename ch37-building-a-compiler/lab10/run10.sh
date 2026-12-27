#!/bin/sh
# run10.sh - every program through LLVM: tc emits LLVM IR, clang compiles it at -O0 and -O2
for f in tests/hello tests/sums tests/loops tests/calls tests/ir1 tests/consts tests/pressure bench/fib bench/sieve bench/matmul bench/collatz; do
  ./tc $f.tiny > /tmp/x.s && gcc -o /tmp/x /tmp/x.s && /tmp/x > /tmp/x.out; ex=$?
  ./tc --emit-llvm $f.tiny > /tmp/l.ll || exit 1
  r=""
  for O in -O0 -O2; do
    clang $O -o /tmp/l /tmp/l.ll && /tmp/l > /tmp/l.out; el=$?
    if cmp -s /tmp/x.out /tmp/l.out && [ $ex = $el ]; then r="$r $O:same"; else r="$r $O:DIFFERENT"; fi
  done
  printf "%-16s %s\n" $f "$r"
done
