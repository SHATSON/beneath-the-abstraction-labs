#!/bin/bash
# grid.sh - median of 3 runs for each lock, thread count and read percentage
for pct in 0 90 100; do
  for k in mutex spin rw rw_wpref; do
    line="$k $pct%:"
    for n in 1 2 4; do
      m=$(for i in 1 2 3; do ./lockbench $k $n $pct; done | awk '{print $8}' | sort -n | sed -n 2p)
      line="$line  ${n}T $m"
    done
    echo "$line"
  done
done
