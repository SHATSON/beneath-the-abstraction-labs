#!/bin/sh
# run.sh - three rounds of each mode, then a whole program under ptrace-based tracing
gcc -O2 -Wall -o sysemu sysemu.c || exit 1
for round in 1 2 3; do
  echo "--- round $round"
  for m in native seccomp notify sysemu; do ./sysemu $m 200000 2>/dev/null; done
done
echo "--- dd copying 1 MB one byte at a time (2 million system calls)"
t0=$(date +%s.%N); dd if=/dev/zero of=/dev/null bs=1 count=1000000 status=none; t1=$(date +%s.%N)
strace -f -o /dev/null dd if=/dev/zero of=/dev/null bs=1 count=1000000 status=none; t2=$(date +%s.%N)
echo "native: $(echo "$t1 - $t0" | bc) s   under strace (two ptrace stops per call): $(echo "$t2 - $t1" | bc) s"
