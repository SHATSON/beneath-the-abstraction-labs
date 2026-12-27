#!/bin/sh
# phases.sh - 80 s normal, 80 s with a slow database, 80 s with 10% errors.
python3 load.py 240 &
date +%s > t0; sleep 80
echo slowdb > fault.txt; date +%s > t1; sleep 80
echo errors > fault.txt; date +%s > t2; sleep 80
rm -f fault.txt; date +%s > t3; wait
