#!/bin/sh
# run.sh - 1. try the real energy counters; 2. check rapl.py against a fake counter that wraps;
# 3. time both algorithms (and, on hardware with RAPL, measure their energy).
P=/usr/lib/linux-tools/6.8.0-155-generic/perf
echo "== 1. real RAPL"; ls /sys/class/powercap 2>&1; $P list 2>/dev/null | grep -c -E "power/energy" ; python3 rapl.py -- true
echo "== 2. fake counter: 15 W, wrapping at 1,000,000 uJ"
rm -rf fake; mkdir fake; python3 fake_rapl.py fake 15 1000000 & F=$!; sleep 0.5
python3 rapl.py --root fake -- sleep 2; kill $F
echo "== 3. the algorithms"
for alg in naive blocked; do /usr/bin/time -f "%e s elapsed, %U s user, %M KB max RSS" ./algos $alg 1536; done
