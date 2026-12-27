#!/bin/sh
# run.sh - each mode with CPU 1's idle entries and exits recorded from the power:cpu_idle tracepoint.
P=/usr/lib/linux-tools/6.8.0-155-generic/perf
for mode in idle awake; do
  $P record -q -C 1 -e power:cpu_idle -o $mode.data -- ./wake $mode
  $P script -i $mode.data -F time,event,trace 2>/dev/null > $mode.txt
  python3 residency.py $mode.txt
done
