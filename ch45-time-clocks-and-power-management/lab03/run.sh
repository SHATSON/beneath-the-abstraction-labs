#!/bin/sh
# run.sh - start the reference (250 ms ahead of the system clock, running 40 ppm fast), let chronyd
# discipline the system clock for 300 s, then stop and reset the kernel's frequency and offset.
python3 timex.py
python3 refclock.py 250 40 & REF=$!
sleep 1
chronyd -d -f chrony.conf > chronyd.out 2>&1 & CHR=$!
for i in $(seq 1 6); do sleep 50; chronyc -n tracking | grep -E "System time|Frequency|Residual|Skew" | tr -s ' ' | paste -sd ' '; done
kill $CHR $REF; sleep 1
python3 timex.py
