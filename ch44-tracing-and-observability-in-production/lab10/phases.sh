#!/bin/sh
# phases.sh - 6 min clean (fills the longest demo window), 4 min at 10% errors, 2 min at 30%, 1 min clean.
python3 load.py 780 &
date +%s > t0; sleep 360
echo errors > fault.txt; date +%s > t1; sleep 240
echo outage > fault.txt; date +%s > t2; sleep 120
rm -f fault.txt; date +%s > t3; wait; date +%s > t4
