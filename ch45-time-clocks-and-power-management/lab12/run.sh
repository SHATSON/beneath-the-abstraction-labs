#!/bin/sh
# run.sh - the same two tasks spread over two CPUs in step, spread with task B 5 ms out of step, and
# packed onto one CPU, in step and out of step, with idle states recorded on both CPUs.
P=/usr/lib/linux-tools/6.8.0-155-generic/perf
for layout in "spread 0 1 0" "spread-offset 0 1 5" "packed 0 0 0" "packed-offset 0 0 5"; do
  set -- $layout; echo "== $1"
  $P record -q -a -e power:cpu_idle -o $1.data -- ./tasks $2 $3 10 $4
  $P script -i $1.data -F cpu,time,trace 2>/dev/null > $1.txt
  python3 idle.py $1.txt | tee $1.idle
done
