#!/bin/sh
# run.sh - the simulated-crash test (correct, then with a deliberate bug), timings, a real process crash
python3.12 crashtest.py
echo "### the same test against a replay that applies changes before their COMMIT record"
BUGGY=1 python3.12 crashtest.py
python3.12 timing.py
