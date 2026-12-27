#!/bin/sh
# run.sh - tracing cost per event, with and without busy work between events, on 1 and 2 threads.
for th in 1 2; do for w in 0 200; do
  ./bench $th 2000000 $w off; ./bench $th 2000000 $w; python3 check.py 2000000 | tail -1
done; done
echo "== a 256-event ring, so the consumer (which naps 1 ms when idle) falls behind"
./bench_small 2 2000000 0; python3 check.py 2000000
