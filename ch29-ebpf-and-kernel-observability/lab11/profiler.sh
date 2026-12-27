#!/bin/sh
# profiler.sh - a continuous whole-system CPU profiler: sample every CPU at 99 Hz, kernel and
# user stacks, and write one folded-stack file per WINDOW-second window into ./out/, forever
# (here: for ROUNDS windows). Render any window, or several, with flamegraph.pl.
# Usage: ./profiler.sh WINDOW ROUNDS
W=${1:-10}; R=${2:-3}
mkdir -p out
i=0
while [ $i -lt $R ]; do
  f=out/$(date +%H%M%S).folded
  # perf-style stack output, one map entry per unique (process, kernel stack, user stack)
  timeout $((W + 30)) bpftrace -f text -e '
    profile:hz:99 { @[comm, kstack(perf), ustack(perf)] = count(); }
    interval:s:'$W' { exit(); }' 2>/dev/null > raw.txt
  python3 fold.py < raw.txt > $f
  echo "window $i: $(wc -l < $f) unique stacks, $(awk '{s+=$NF} END {print s}' $f) samples -> $f"
  i=$((i + 1))
done
