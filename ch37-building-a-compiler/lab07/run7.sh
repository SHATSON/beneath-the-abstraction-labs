#!/bin/sh
# run7.sh - every test at -O0 (SSA only) and -O1: the outputs must match; count interpreted instructions
for t in hello sums loops calls ir1 consts; do
  for O in -O0 -O1; do
    printf "%-7s %s  " $t $O
    ./opt $O tests/$t.tiny --run 2>&1 >/tmp/out$O.txt | grep -o '[0-9]* IR instructions executed' | tr -d '\n'
    printf "   output md5 %s\n" $(md5sum < /tmp/out$O.txt | cut -c1-8)
  done
done
