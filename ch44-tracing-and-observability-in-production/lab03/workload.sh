#!/bin/sh
# workload.sh - two CPU hogs for 1 s, and a periodic task that wakes every 5 ms.
( timeout 1 sh -c 'while :; do :; done' ) &
( timeout 1 sh -c 'while :; do :; done' ) &
python3 -c '
import time
for i in range(150): time.sleep(0.005)
' &
wait
